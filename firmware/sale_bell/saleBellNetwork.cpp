#include <WiFi.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include "saleBellNetwork.h"
#include "secrets.h"

static String wifiStatus = "Connecting to Wi-Fi...";
static unsigned long wifiStartTime = 0;
static unsigned long lastWifiCheck = 0;
static constexpr unsigned long WIFI_TIMEOUT_MS = 20000;
static constexpr const char* WIFI_NAMESPACE = "sb-wifi";
static constexpr const char* WIFI_KEY = "credentials";

// Remember the current network so a failed change can be rolled back.
static String activeSSID;
static String activePassword;
static String candidateSSID;
static String candidatePassword;
static String changeResult;
static bool testingNetwork = false;
static bool waitingForDisconnect = false;
static bool bootSavedAttempt = false;

static bool validateWiFiCredentials(const String& ssid, const String& password) {
    if (ssid.length() == 0 || ssid.length() > 32) return false;
    return password.length() == 0 ||
           (password.length() >= 8 && password.length() <= 63);
}

bool saveWiFiCredentials(const String& ssid, const String& password) {
    if (!validateWiFiCredentials(ssid, password)) return false;
    JsonDocument doc;
    doc["ssid"] = ssid;
    doc["password"] = password;
    if (doc.overflowed()) return false;

    String credentials;
    size_t serialized = serializeJson(doc, credentials);
    if (serialized == 0 || serialized != measureJson(doc) ||
        serialized != credentials.length()) return false;

    Preferences prefs;
    if (!prefs.begin(WIFI_NAMESPACE, false)) {
        Serial.println("Wi-Fi storage unavailable");
        return false;
    }
    size_t written = prefs.putString(WIFI_KEY, credentials);
    prefs.end();
    if (written != credentials.length()) {
        Serial.println("Wi-Fi credentials could not be saved");
        return false;
    }
    Serial.println("Wi-Fi credentials saved");
    return true;
}

bool loadWiFiCredentials(String& ssid, String& password) {
    Preferences prefs;
    if (!prefs.begin(WIFI_NAMESPACE, true)) return false;
    if (!prefs.isKey(WIFI_KEY)) {
        prefs.end();
        return false;
    }
    String credentials = prefs.getString(WIFI_KEY, "");
    prefs.end();
    if (credentials.length() == 0) return false;

    JsonDocument doc;
    if (deserializeJson(doc, credentials)) return false;
    if (!doc["ssid"].is<const char*>() ||
        !doc["password"].is<const char*>()) return false;

    String savedSSID = doc["ssid"].as<String>();
    String savedPassword = doc["password"].as<String>();
    if (!validateWiFiCredentials(savedSSID, savedPassword)) return false;
    ssid = savedSSID;
    password = savedPassword;
    return true;
}

// Only our Preferences record decides which network is remembered at startup.
static void beginNetwork(const String& ssid, const String& password,
                         bool autoReconnect, bool disconnectFirst) {
    WiFi.setAutoReconnect(false);
    if (disconnectFirst) WiFi.disconnect(false, false);
    WiFi.setAutoReconnect(autoReconnect);
    wifiStartTime = millis();
    WiFi.begin(ssid.c_str(), password.length() ? password.c_str() : nullptr);
}

void connectWiFi() {
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    bootSavedAttempt = loadWiFiCredentials(activeSSID, activePassword);

    if (bootSavedAttempt) {
        Serial.println("Using saved Wi-Fi credentials");
    } else {
        activeSSID = WIFI_SSID;
        activePassword = WIFI_PASSWORD;
        Serial.println("Using development Wi-Fi credentials");
    }
    beginNetwork(activeSSID, activePassword, true, false);
}

bool startWiFiChange(const String& ssid, const String& password) {
    if (testingNetwork) return false;
    if (!validateWiFiCredentials(ssid, password)) {
        changeResult = "SSID must be 1-32 bytes; password empty or 8-63 bytes";
        return false;
    }

    bootSavedAttempt = false;
    candidateSSID = ssid;
    candidatePassword = password;
    testingNetwork = true;
    waitingForDisconnect = true;
    changeResult = "Testing network - please wait";
    wifiStatus = "Testing Wi-Fi...";
    Serial.println("Testing new Wi-Fi connection");
    // Wait for the old connection to end before trying a password, even if
    // the new network has the same SSID as the old one.
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, false);
    wifiStartTime = millis();
    return true;
}

bool wifiChangeInProgress() { return testingNetwork; }
const String& getWiFiChangeResult() { return changeResult; }

static void finishTrial(bool connected) {
    // Save only after the new connection succeeds.
    if (connected && saveWiFiCredentials(candidateSSID, candidatePassword)) {
        activeSSID = candidateSSID;
        activePassword = candidatePassword;
        WiFi.setAutoReconnect(true);
        changeResult = "Connected and saved";
        Serial.println("New Wi-Fi network connected and saved");
    } else {
        changeResult = connected
            ? "Save failed - reconnecting to previous network"
            : "Connection failed - reconnecting to previous network";
        Serial.println(changeResult);
        beginNetwork(activeSSID, activePassword, true, true);
    }
    candidateSSID = "";
    candidatePassword = "";
    testingNetwork = false;
    waitingForDisconnect = false;
}

bool updateWiFiStatus() {
    if (millis() - lastWifiCheck < 500) return false;
    lastWifiCheck = millis();

    bool trialFinished = false;

    if (testingNetwork) {
        if (waitingForDisconnect) {
            if (WiFi.status() != WL_CONNECTED) {
                waitingForDisconnect = false;
                beginNetwork(candidateSSID, candidatePassword, false, false);
            } else if (millis() - wifiStartTime >= 3000) {
                finishTrial(false);
                trialFinished = true;
            }
        } else if (millis() - wifiStartTime >= 1000 &&
            WiFi.status() == WL_CONNECTED && WiFi.SSID() == candidateSSID) {
            finishTrial(true);
            trialFinished = true;
        } else if (millis() - wifiStartTime >= WIFI_TIMEOUT_MS) {
            finishTrial(false);
            trialFinished = true;
        }
    } else if (bootSavedAttempt) {
        if (WiFi.status() == WL_CONNECTED) {
            bootSavedAttempt = false;
        } else if (millis() - wifiStartTime >= WIFI_TIMEOUT_MS) {
            // Keep the saved record intact; the fallback is for this boot.
            bootSavedAttempt = false;
            activeSSID = WIFI_SSID;
            activePassword = WIFI_PASSWORD;
            changeResult = "Saved network unavailable - trying development network";
            Serial.println(changeResult);
            beginNetwork(activeSSID, activePassword, true, true);
            trialFinished = true;
        }
    }

    String newStatus;
    if (testingNetwork) newStatus = "Testing Wi-Fi...";
    else if (WiFi.status() == WL_CONNECTED) newStatus = "Wi-Fi connected";
    else if (millis() - wifiStartTime < WIFI_TIMEOUT_MS) newStatus = "Connecting to Wi-Fi...";
    else newStatus = "Wi-Fi disconnected";

    if (newStatus != wifiStatus) {
        wifiStatus = newStatus;
        return true;
    }
    return trialFinished;
}

const String& getWiFiStatus() { return wifiStatus; }
