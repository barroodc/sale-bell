#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include <string.h>
#include "saleBellRecovery.h"
#include "saleBellMode.h"
#include "adafruitCertificate.h"

namespace {
constexpr int PAGE_SIZE = 25;
constexpr unsigned long PAGE_DELAY_MS = 2000;
constexpr unsigned long RETRY_DELAY_MS = 30000;
constexpr unsigned long REFRESH_DELAY_MS = 300000;
constexpr uint64_t CLOCK_MIN = 1735689600ULL;
constexpr uint64_t OVERLAP_SECONDS = 180;
constexpr size_t MAX_RESPONSE_BYTES = 180000;
constexpr const char* NAMESPACE = "sb-recovery";
String baseURL;
String queryURL;
String beforeToken;
RecoveryHandler eventHandler = nullptr;
// Credentials are owned by the Cloud module. Avoid defining them twice.
const char* recoveryApiKey = nullptr;
bool enabled = false;
bool sweeping = false;
bool nextPagePending = false;
unsigned long nextAttempt = 0;
uint64_t snapshot = 0;
unsigned int pageCount = 0;
unsigned int recordCount = 0;

String encodeSegment(const String& value) {
    const char* hex = "0123456789ABCDEF";
    String result;
    for (unsigned int i=0; i<value.length(); i++) {
        unsigned char c = value[i];
        if ((c>='a'&&c<='z') || (c>='A'&&c<='Z') ||
            (c>='0'&&c<='9') || c=='-' || c=='_' || c=='.' || c=='~') result += char(c);
        else {
            result += '%';
            result += hex[c >> 4];
            result += hex[c & 15];
        }
    }
    return result;
}

// One-time Live re-scan from the retained feed after the recovery fix.
// The existing event journal and its stable IDs are untouched.
const char* checkpointKey() { return isDemoMode() ? "demo-v1" : "live-v2"; }

uint64_t loadCheckpoint() {
    Preferences prefs;
    if (!prefs.begin(NAMESPACE, true)) return 0;
    uint64_t value = prefs.getULong64(checkpointKey(), 0);
    prefs.end();
    return value;
}

bool saveCheckpoint(uint64_t timestamp) {
    Preferences prefs;
    if (!prefs.begin(NAMESPACE, false)) return false;
    size_t written = prefs.putULong64(checkpointKey(), timestamp);
    prefs.end();
    return written == sizeof(uint64_t);
}

String utcString(uint64_t stamp) {
    time_t t = static_cast<time_t>(stamp);
    struct tm utc = {};
    if (!gmtime_r(&t, &utc)) return "";
    char buffer[25] = {};
    if (!strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc)) return "";
    return String(buffer);
}

bool beginSweep() {
    time_t now = time(nullptr);
    if (now < static_cast<time_t>(CLOCK_MIN)) return false;
    // Anchor every page to the same point in time; MQTT receives newer events.
    snapshot = static_cast<uint64_t>(now) + 1;
    uint64_t checkpoint = loadCheckpoint();
    String end = utcString(snapshot);
    if (!end.length()) return false;
    queryURL = baseURL + "?limit=" + String(PAGE_SIZE) + "&include=value&end_time=" + end;
    if (checkpoint >= CLOCK_MIN && checkpoint <= snapshot) {
        String start = utcString(checkpoint - OVERLAP_SECONDS);
        if (!start.length()) return false;
        queryURL += "&start_time=" + start;
    }
    beforeToken = "";
    pageCount = 0;
    recordCount = 0;
    sweeping = true;
    Serial.println("Offline recovery started");
    return true;
}

// Adafruit's Link header lists the current URL first and the next URL second.
// Only extract a pagination token from our exact feed URL, never send secrets
// to a destination taken from the response.
enum class PageLink { Done, Next, Invalid };
PageLink nextPageToken(const String& link, size_t rows, const String& current, String& next) {
    next = "";
    if (!link.length()) return rows < PAGE_SIZE ? PageLink::Done : PageLink::Invalid;
    int separator = link.indexOf(',');
    if (separator < 0) {
        return link.indexOf("rel=\"next\"") >= 0 ? PageLink::Invalid : PageLink::Done;
    }
    int left = link.indexOf('<', separator + 1);
    int right = left < 0 ? -1 : link.indexOf('>', left + 1);
    if (left < 0 || right < 0) return PageLink::Invalid;
    String url = link.substring(left + 1, right);
    String expected = baseURL + "?";
    if (!url.startsWith(expected)) return PageLink::Invalid;
    int pos = url.indexOf("before=", expected.length());
    if (pos < 0 || (pos != static_cast<int>(expected.length()) && url[pos-1]!='&')) return PageLink::Invalid;
    int end = url.indexOf('&', pos + 7);
    next = end < 0 ? url.substring(pos + 7) : url.substring(pos + 7, end);
    if (next.length() == 0 || next.length() > 1024 || next == current) return PageLink::Invalid;
    for (unsigned int i=0; i<next.length(); i++) {
        char c = next[i];
        if (!((c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') ||
              c=='-' || c=='_' || c=='.' || c=='~' || c=='%' || c=='=' || c=='+' || c=='/'))
            return PageLink::Invalid;
    }
    return PageLink::Next;
}

void retryPage(const char* reason) {
    Serial.println(reason);
    nextPagePending = false;
    nextAttempt = millis() + RETRY_DELAY_MS;
}

void fetchPage() {
    String url = queryURL;
    if (beforeToken.length()) url += "&before=" + beforeToken;
    // Cloud releases MQTT TLS before this request to conserve DMA memory.
    WiFiClientSecure client;
    client.setCACert(ADAFRUIT_ROOT_CA);
    client.setHandshakeTimeout(5);
    HTTPClient http;
    http.setConnectTimeout(4000);
    http.setTimeout(4000);
    if (!http.begin(client, url)) {
        retryPage("Offline recovery HTTP setup failed - retrying");
        return;
    }
    const char* headers[] = {"Link"};
    http.collectHeaders(headers, 1);
    http.addHeader("X-AIO-Key", recoveryApiKey);
    int status = http.GET();
    if (status != 200) {
        Serial.printf("Offline recovery HTTP %d\n", status);
        http.end();
        retryPage("Offline recovery request failed - retrying");
        return;
    }
    int contentLength = http.getSize();
    if (contentLength > static_cast<int>(MAX_RESPONSE_BYTES)) {
        http.end();
        retryPage("Offline recovery page too large - retrying");
        return;
    }
    String link = http.header("Link");
    String body = http.getString();
    http.end();
    client.stop();
    if (!body.length() || body.length() > MAX_RESPONSE_BYTES ||
        (contentLength >= 0 && body.length() != static_cast<unsigned int>(contentLength))) {
        retryPage("Offline recovery incomplete response - retrying");
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, body) || !doc.is<JsonArray>()) {
        retryPage("Offline recovery invalid response - retrying");
        return;
    }
    JsonArray rows = doc.as<JsonArray>();
    if (rows.size() > PAGE_SIZE) {
        retryPage("Offline recovery unexpected page size - retrying");
        return;
    }
    String next;
    PageLink linkStatus = nextPageToken(link, rows.size(), beforeToken, next);
    if (linkStatus == PageLink::Invalid) {
        retryPage("Offline recovery pagination invalid - retrying");
        return;
    }

    // REST returns newest-first. Process each page oldest-first; activity is
    // sorted by timestamp independently, so live and recovered events can mix.
    for (size_t i=rows.size(); i>0; i--) {
        JsonVariantConst row = rows[i-1];
        if (!row["value"].is<const char*>()) {
            Serial.println("Offline recovery ignored non-event data");
            continue;
        }
        const char* payload = row["value"].as<const char*>();
        if (!eventHandler(payload, strlen(payload))) {
            retryPage("Offline recovery event not saved - retrying page");
            return;
        }
    }
    recordCount += static_cast<unsigned int>(rows.size());
    pageCount++;
    if (linkStatus == PageLink::Next) {
        beforeToken = next;
        nextPagePending = true;
        nextAttempt = millis() + PAGE_DELAY_MS;
        return;
    }

    // Never advance the checkpoint during a partial or unsuccessful recovery.
    if (!saveCheckpoint(snapshot)) {
        sweeping = false;
        retryPage("Offline recovery checkpoint save failed - retrying");
        return;
    }
    Serial.printf("Offline recovery complete: %u records checked across %u page(s)\n",
                  recordCount, pageCount);
    sweeping = false;
    nextPagePending = false;
    nextAttempt = millis() + REFRESH_DELAY_MS;
}
} // namespace

void setupRecovery(const char* username, const char* apiKey,
                   const String& feedKey, RecoveryHandler handler) {
    eventHandler = handler;
    recoveryApiKey = apiKey;
    baseURL = String("https://io.adafruit.com/api/v2/") +
              encodeSegment(String(username)) + "/feeds/" +
              encodeSegment(feedKey) + "/data";
    enabled = false;
}

void scheduleRecovery() {
    enabled = eventHandler != nullptr && recoveryApiKey != nullptr;
    sweeping = false;
    nextPagePending = false;
    nextAttempt = millis();
}

void pauseRecovery() {
    enabled = false;
    sweeping = false;
    nextPagePending = false;
    beforeToken = "";
}

bool recoveryDue() {
    return enabled && WiFi.status() == WL_CONNECTED &&
           static_cast<int32_t>(millis() - nextAttempt) >= 0;
}

bool recoveryAwaitingNextPage() {
    return enabled && nextPagePending;
}

void updateRecovery() {
    if (!recoveryDue()) return;
    nextPagePending = false;
    if (!sweeping && !beginSweep()) {
        nextAttempt = millis() + RETRY_DELAY_MS;
        return;
    }
    fetchPage();
}
