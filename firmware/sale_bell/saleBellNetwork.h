#pragma once

#include <Arduino.h>

void connectWiFi();
bool updateWiFiStatus();
const String& getWiFiStatus();