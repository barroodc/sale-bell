#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <set>
#include <string>
#include <utility>

#include "saleBellStorage.h"
#include "saleBellMode.h"

static bool storageReady = false;
static bool historyReady = false;

static const char* EVENTS_FILE = nullptr;

// Keep track of previously saved marketplace and event IDs
using EventKey = std::pair<std::string, std::string>;

static std::set<EventKey> savedEventKeys;

// Create a unique key using the marketplace and event ID
static EventKey createEventKey(const MarketplaceEvent& event) {
    return {
        event.platform.c_str(),
        event.id.c_str()
    };
}

bool initializeStorage() {

    EVENTS_FILE = isDemoMode()
        ? "/events.jsonl"
        : "/live-events.jsonl";

    historyReady = false;
    savedEventKeys.clear();

    storageReady = LittleFS.begin(false);

    if (!storageReady) {
        Serial.println("Failed to initialize filesystem");
        return false;
    }

    Serial.println("Filesystem initialized successfully");

    Serial.print("Total storage bytes: ");
    Serial.println(LittleFS.totalBytes());

    Serial.print("Used storage bytes: ");
    Serial.println(LittleFS.usedBytes());

    return true;
}

bool hasSavedMarketplaceEvent(const MarketplaceEvent& event) {

    EventKey key = createEventKey(event);

    return savedEventKeys.find(key) != savedEventKeys.end();
}

bool saveMarketplaceEvent(const MarketplaceEvent& event) {

    if (!storageReady || !historyReady) {
        Serial.println("Storage or history unavailable");
        return false;
    }

    if (hasSavedMarketplaceEvent(event)) {
        return false;
    }

    JsonDocument doc;

    doc["id"] = event.id;
    doc["platform"] = event.platform;
    doc["type"] = event.type;
    doc["itemName"] = event.itemName;
    doc["amountCents"] = event.amountCents;
    doc["timestamp"] = event.timestamp;

    String eventLine;
    serializeJson(doc, eventLine);

    eventLine += "\n";

    File file = LittleFS.open(EVENTS_FILE, FILE_APPEND);

    if (!file) {
        Serial.println("Failed to open event history");
        return false;
    }

    size_t bytesWritten = file.print(eventLine);

    file.close();

    if (bytesWritten != eventLine.length()) {
        Serial.println("Failed to save complete event");
        historyReady = false;
        return false;
    }

    // Remember the event only after successfully writing it
    savedEventKeys.insert(createEventKey(event));

    Serial.println("Marketplace event saved successfully");

    return true;
}

void restoreMarketplaceEvents(void (*handler)(MarketplaceEvent)) {

    if (!storageReady || handler == nullptr) {
        return;
    }

    historyReady = false;
    savedEventKeys.clear();

    if (!LittleFS.exists(EVENTS_FILE)) {
        Serial.println("No saved marketplace events");
        historyReady = true;
        return;
    }

    File file = LittleFS.open(EVENTS_FILE, FILE_READ);

    if (!file) {
        Serial.println("Failed to read event history");
        return;
    }

    int restoredCount = 0;
    int skippedCount = 0;
    int duplicateCount = 0;

    while (file.available()) {

        String line = file.readStringUntil('\n');
        line.trim();

        if (line.length() == 0) {
            continue;
        }

        JsonDocument doc;

        DeserializationError error = deserializeJson(doc, line);

        if (error) {
            skippedCount++;
            continue;
        }

        MarketplaceEvent event = {
            doc["id"] | "",
            doc["platform"] | "",
            doc["type"] | "",
            doc["itemName"] | "",
            doc["amountCents"] | 0,
            doc["timestamp"] | ""
        };

        if (event.id.length() == 0 ||
            event.timestamp.length() == 0 ||
            !doc["amountCents"].is<int>() ||
            event.amountCents < 0 ||
            event.amountCents > 100000000) {
            skippedCount++;
            continue;
        }

        if (event.platform != "poshmark" &&
            event.platform != "depop" &&
            event.platform != "vinted" &&
            event.platform != "ebay") {
            skippedCount++;
            continue;
        }

        if (event.type != "sale" &&
            event.type != "offer" &&
            event.type != "message") {
            skippedCount++;
            continue;
        }

        // Skip duplicates already present in the saved history
        if (hasSavedMarketplaceEvent(event)) {
            duplicateCount++;
            continue;
        }

        // Rebuild our collection of previously saved event IDs
        savedEventKeys.insert(createEventKey(event));

        handler(event);

        restoredCount++;
    }

    file.close();

    historyReady = true;

    Serial.print("Restored marketplace events: ");
    Serial.println(restoredCount);

    Serial.print("Skipped invalid saved events: ");
    Serial.println(skippedCount);

    Serial.print("Skipped duplicate saved events: ");
    Serial.println(duplicateCount);

    Serial.print("Tracked event IDs: ");
    Serial.println(savedEventKeys.size());
}