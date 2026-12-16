#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <math.h>
#include <time.h>

#include "saleBellCloud.h"
#include "arduino_secrets.h"
#include "adafruitCertificate.h"
#include "saleBellReports.h"
#include "saleBellMode.h"

static WiFiClientSecure secureClient;
static PubSubClient mqttClient(secureClient);

static String feedTopic;
static unsigned long lastConnectionAttempt = 0;
static bool clockSyncStarted = false;
static bool cloudReady = false;
static void (*eventHandler)(MarketplaceEvent) = nullptr;

// Runs whenever a cloud message arrives
static void onCloudMessage(
    char* topic,
    byte* payload,
    unsigned int length
) {

    if (topic == nullptr || feedTopic != topic) {
    Serial.println("Unexpected cloud topic ignored");
    return;
}

    JsonDocument doc;

    // Convert incoming JSON text into structured data
    DeserializationError error = deserializeJson(
        doc,
        reinterpret_cast<const char*>(payload),
        length
    );

    if (error) {
        Serial.println("Invalid JSON received");
        return;
    }

    const String source = doc["source"] | "";

    // Live mode requires an explicitly classified marketplace event
    if (!isDemoMode() && source != "marketplace-email") {
    Serial.println("Unrecognized live event ignored");
    return;
    }

   // Keep live marketplace events out of demo history
    if (isDemoMode() && source == "marketplace-email") {
    Serial.println("Live event ignored in demo mode");
    return;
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
        return;
    }

    // Check that the event has an ID
    if (id.length() == 0) {
        return;
    }

    // Check that the marketplace is supported
    if (platform != "poshmark" &&
        platform != "depop" &&
        platform != "vinted" &&
        platform != "ebay") {
        return;
    }

    // Check that the event type is supported
    if (type != "sale" &&
        type != "offer" &&
        type != "message") {
        return;
    }

    int amountCents = 0;

    // Sales and offers require a valid monetary amount
    if (type == "sale" || type == "offer") {

        if (!doc["amount"].is<double>() ||
            currency != "USD") {
            return;
        }

        double amount = doc["amount"].as<double>();

        if (!isfinite(amount) ||
            amount < 0 ||
            amount > 1000000) {
            return;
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

    // Pass the event to our existing event handler
    if (eventHandler != nullptr) {
        eventHandler(event);
        Serial.println("Cloud event forwarded to handler");
    }
}

void setupCloud(void (*handler)(MarketplaceEvent)) {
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

    feedTopic = String(AIO_USERNAME)
            + "/feeds/"
            + (isDemoMode()
                ? AIO_FEED_KEY
                : "sale-bell-live-events");

    Serial.print("Selected cloud feed: ");
    Serial.println(feedTopic);

    cloudReady = true;
}

void updateCloud() {
    if (!cloudReady || WiFi.status() != WL_CONNECTED) {
        return;
    }

    // Synchronize the clock for certificate verification
    if (!clockSyncStarted) {
        configTzTime(SALE_BELL_TIME_ZONE,"pool.ntp.org","time.nist.gov");
        clockSyncStarted = true;
    }

    // Wait until the clock has a reasonable date
    if (time(nullptr) < 1735689600) {
        return;
    }

    // Keep listening if already connected
    if (mqttClient.connected()) {
        mqttClient.loop();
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
        }

    } else {
        Serial.print("MQTT connection failed: ");
        Serial.println(mqttClient.state());
    }
}