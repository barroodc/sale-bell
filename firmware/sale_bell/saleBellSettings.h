#pragma once

#include <Arduino.h>

struct SaleBellSettings {
    bool muted = false;
    bool workMode = false;
    bool demoMode = true;
    uint8_t volumePercent = 25;
};

void initializeSettings();
const SaleBellSettings& getSettings();
void setMuted(bool muted);
void setWorkMode(bool enabled);
void setVolumePercent(int percent);
bool notificationsAudible();

// Save the requested mode for the next boot without changing the active mode.
bool saveDemoModeForRestart(bool enabled);