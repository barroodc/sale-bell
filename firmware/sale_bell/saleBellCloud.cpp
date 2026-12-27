#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include <time.h>
#include <esp_heap_caps.h>

#include "saleBellCloud.h"
#include "arduino_secrets.h"
#include "adafruitCertificate.h"
#include "saleBellReports.h"
#include "saleBellMode.h"
#include "saleBellRecovery.h"

static WiFiClientSecure secureClient;
static PubSubClient mqttClient(secureClient);

static String feedTopic;
static unsigned long lastConnectionAttempt = 0;
static bool clockSyncStarted = false;
static bool cloudReady = false;
static bool wifiWasConnected = false;
static bool recoveryScheduled = false;
static bool (*eventHandler)(MarketplaceEvent, bool) = nullptr;

// Both MQTT and historical REST data use the same validation path.
// Malformed or wrong-mode records are intentionally ignored; only a storage
// failure requests a recovery retry.
static bool processPayload(const char* payload, size_t length, bool recovered) {
    JsonDocument doc;

    // Convert incoming JSON text into structured data
    DeserializationError error = deserializeJson(
        doc,
        payload,
        length
    );

    if (error) {
        if (error == DeserializationError::NoMemory) return false;
        Serial.println("Invalid JSON received");
        return true;
    }

    const String source = doc["source"] | "";

    // Live mode requires an explicitly classified marketplace event
    if (!isDemoMode() && source != "marketplace-email") {
    Serial.println("Unrecognized live event ignored");
    return true;
    }

   // Keep live marketplace events out of demo history
    if (isDemoMode() && source == "marketplace-email") {
    Serial.println("Live event ignored in demo mode");
    return true;
   }

    // Extract event information
    String id = doc["id"] | "";
    String platform = doc["platform"] | "";
    String type = doc["type"] | "";
    String itemName = doc["itemName"] | "";
    String currency = doc["currency"] | "";
    const String timestamp = doc["timestamp"] | "";

    // Check that the event has a timestamp
    if (timestamp.length() == 0) {
        Serial.println("Missing event timestamp");
        return true;
    }

    // Check that the event has an ID
    if (id.length() == 0) {
        return true;
    }

    // Check that the marketplace is supported
    if (platform != "poshmark" &&
        platform != "depop" &&
        platform != "vinted" &&
        platform != "ebay") {
        return true;
    }

    // Check that the event type is supported
    if (type != "sale" &&
        type != "offer" &&
        type != "message") {
        return true;
    }

    int amountCents = 0;

    // Sales and offers require a valid monetary amount
    if (type == "sale" || type == "offer") {

        if (!doc["amount"].is<double>() ||
            currency != "USD") {
            return true;
        }

        double amount = doc["amount"].as<double>();

        if (!isfinite(amount) ||
            amount < 0 ||
            amount > 1000000) {
            return true;
        }

        amountCents = static_cast<int>(
            lround(amount * 100.0)
        );
    }

    // Create a firmware marketplace event
    MarketplaceEvent event = {
        id,
        platform,
        type,
        itemName,
        amountCents,
        timestamp
    };

    // Historical imports should not trigger notifications.
const bool historicalImport = doc["historical"].is<bool>() &&
                              doc["historical"].as<bool>();

return eventHandler != nullptr &&
       eventHandler(event, recovered || historicalImport);
}

static bool handleRecoveredPayload(const char* payload, size_t length) {
    return processPayload(payload, length, true);
}

static void onCloudMessage(char* topic, byte* payload, unsigned int length) {
    if (topic == nullptr || feedTopic != topic) {
        Serial.println("Unexpected cloud topic ignored");
        return;
    }
    if (!processPayload(reinterpret_cast<const char*>(payload), length, false)) {
        Serial.println("Cloud event not saved - recovery will retry");
        scheduleRecovery();
    }
}

void setupCloud(bool (*handler)(MarketplaceEvent, bool recovered)) {
    eventHandler = handler;
    secureClient.setCACert(ADAFRUIT_ROOT_CA);
    secureClient.setHandshakeTimeout(5);

    mqttClient.setServer("io.adafruit.com", 8883);
    mqttClient.setCallback(onCloudMessage);
    mqttClient.setSocketTimeout(5);

    if (!mqttClient.setBufferSize(2048)) {
        Serial.println("MQTT buffer setup failed");
        return;
    }

    String feedKey = isDemoMode() ? AIO_FEED_KEY : "sale-bell-live-events";
    feedTopic = String(AIO_USERNAME) + "/feeds/" + feedKey;
    setupRecovery(AIO_USERNAME, AIO_KEY, feedKey, handleRecoveredPayload);

    Serial.print("Selected cloud feed: ");
    Serial.println(feedTopic);

    cloudReady = true;
}

void resetCloudConnection() {
    pauseRecovery();
    recoveryScheduled = false;
    // Discard the old MQTT/TLS transport before using a different network.
    if (mqttClient.connected()) mqttClient.disconnect();
    secureClient.stop();
    wifiWasConnected = false;
    lastConnectionAttempt = millis() - 10000UL;
}

void updateCloud() {
    if (!cloudReady) return;
    if (WiFi.status() != WL_CONNECTED) {
        if (wifiWasConnected) resetCloudConnection();
        return;
    }
    wifiWasConnected = true;

    // Synchronize the clock for certificate verification
    if (!clockSyncStarted) {
        configTzTime(SALE_BELL_TIME_ZONE,"pool.ntp.org","time.nist.gov");
        clockSyncStarted = true;
    }

    // Wait until the clock has a reasonable date
    if (time(nullptr) < 1735689600) {
        return;
    }

    // Run offline HTTPS and MQTT TLS one at a time. A large history can
    // leave insufficient internal DMA memory for two encrypted transports.
    // Schedule independently of MQTT, so a broken subscription cannot
    // prevent the REST recovery loop from running.
    if (!recoveryScheduled) {
        scheduleRecovery();
        recoveryScheduled = true;
    }

    if (recoveryDue()) {
        if (mqttClient.connected()) {
            // Drain any currently available notification before releasing TLS.
            mqttClient.loop();
            if (mqttClient.connected()) mqttClient.disconnect();
        }
        secureClient.stop();
        Serial.printf("Recovery DMA heap: free=%u largest=%u\n",
                      static_cast<unsigned int>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA)),
                      static_cast<unsigned int>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA)));
        updateRecovery();
        // After a finished sweep or failed request, reconnect MQTT promptly.
        // A successful next-page delay is handled below without a TLS churn.
        lastConnectionAttempt = millis() - 10000UL;
        return;
    }
    if (recoveryAwaitingNextPage()) return;

    // Keep receiving live notifications between recovery sweeps and during
    // retry backoff. Do not reset the recovery cursor on MQTT reconnect.
    if (mqttClient.connected()) {
        if (!mqttClient.loop() || !mqttClient.connected()) {
            secureClient.stop();
            // The overlap on the next recovery catches any offline records.
            // A pending failed page retains its bounded retry delay.
            lastConnectionAttempt = millis() - 10000UL;
        }
        return;
    }

    // Limit connection attempts to once every 10 seconds
    if (millis() - lastConnectionAttempt < 10000) {
        return;
    }

    lastConnectionAttempt = millis();

    Serial.println("Connecting to Adafruit IO...");

    String clientId = "sale-bell-" + WiFi.macAddress();
    clientId.replace(":", "");

    if (mqttClient.connect(
        clientId.c_str(),
        AIO_USERNAME,
        AIO_KEY
    )) {
        Serial.println("Adafruit IO connected!");

        if (mqttClient.subscribe(feedTopic.c_str())) {
            Serial.println("Feed subscription requested!");
        } else {
            Serial.println("Subscription failed");
            mqttClient.disconnect();
            secureClient.stop();
        }

    } else {
        secureClient.stop();
        Serial.print("MQTT connection failed: ");
        Serial.println(mqttClient.state());
    }
}