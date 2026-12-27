#pragma once

#include <Arduino.h>

void connectWiFi();
bool updateWiFiStatus();
const String& getWiFiStatus();

// Keep a pending connection attempt from competing with network selection.
void pauseWiFiReconnect();
void resumeWiFiReconnect();

bool saveWiFiCredentials(const String& ssid, const String& password);
bool loadWiFiCredentials(String& ssid, String& password);

// Test a new network before replacing the stored credentials.
bool startWiFiChange(const String& ssid, const String& password);
bool wifiChangeInProgress();
const String& getWiFiChangeResult();