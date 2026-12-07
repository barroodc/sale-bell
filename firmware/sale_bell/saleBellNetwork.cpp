#include <WiFi.h>
#include "saleBellNetwork.h"
#include "secrets.h"

// Keep track of the Wi-Fi connection
static String wifiStatus = "Connecting to Wi-Fi...";
static unsigned long wifiStartTime = 0;
static unsigned long lastWifiCheck = 0;

void connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    wifiStartTime = millis();

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

bool updateWiFiStatus() {
    // Only check every 500 milliseconds
    if (millis() - lastWifiCheck < 500) {
        return false;
    }

    lastWifiCheck = millis();

    String newStatus;

    if (WiFi.status() == WL_CONNECTED) {
        newStatus = "Wi-Fi connected";
    } else if (millis() - wifiStartTime < 20000) {
        newStatus = "Connecting to Wi-Fi...";
    } else {
        newStatus = "Wi-Fi disconnected";
    }

    // Return true if the status changed
    if (newStatus != wifiStatus) {
        wifiStatus = newStatus;
        return true;
    }

    return false;
}

const String& getWiFiStatus() {
    return wifiStatus;
}