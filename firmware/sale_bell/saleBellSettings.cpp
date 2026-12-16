#include "saleBellSettings.h"
#include <Preferences.h>

static SaleBellSettings settings;
static constexpr const char* SETTINGS_NAMESPACE = "salebell-prefs";
static constexpr const char* SETTINGS_KEY = "sound";

// Store the three related settings as one value in NVS.
static uint32_t encodeSettings() {
    return static_cast<uint32_t>(settings.volumePercent) |
           (settings.muted ? 0x100u : 0u) |
           (settings.workMode ? 0x200u : 0u);
}

static void saveSettings() {
    Preferences prefs;
    if (!prefs.begin(SETTINGS_NAMESPACE, false)) {
        Serial.println("Settings storage unavailable; changes are temporary");
        return;
    }
    size_t written = prefs.putUInt(SETTINGS_KEY, encodeSettings());
    prefs.end();
    if (written == sizeof(uint32_t)) {
        Serial.println("Settings saved");
    } else {
        Serial.println("Settings save failed; changes are temporary");
    }
}

void initializeSettings() {
    settings = SaleBellSettings{};
    Preferences prefs;
    if (prefs.begin(SETTINGS_NAMESPACE, false)) {
        uint32_t value = prefs.getUInt(SETTINGS_KEY, 25u);
        settings.demoMode = prefs.getBool("demo", true);
        prefs.end();
        if ((value & ~0x3FFu) == 0 && (value & 0xFFu) <= 100u) {
            settings.volumePercent = static_cast<uint8_t>(value & 0xFFu);
            settings.muted = (value & 0x100u) != 0;
            settings.workMode = (value & 0x200u) != 0;
        }
    } else {
        Serial.println("Settings storage unavailable; using defaults");
    }
    Serial.printf("Settings loaded: volume=%u%%, muted=%s, workMode=%s\n",
                  static_cast<unsigned>(settings.volumePercent),
                  settings.muted ? "true" : "false",
                  settings.workMode ? "true" : "false");
}

const SaleBellSettings& getSettings() { return settings; }

void setMuted(bool muted) {
    if (settings.muted == muted) return;
    settings.muted = muted;
    saveSettings();
}

void setWorkMode(bool enabled) {
    if (settings.workMode == enabled) return;
    settings.workMode = enabled;
    saveSettings();
}

void setVolumePercent(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    if (settings.volumePercent == percent) return;
    settings.volumePercent = static_cast<uint8_t>(percent);
    saveSettings();
}

bool notificationsAudible() {
    return !settings.muted && !settings.workMode && settings.volumePercent > 0;
}

bool saveDemoModeForRestart(bool enabled) {
    Preferences prefs;
    if (!prefs.begin(SETTINGS_NAMESPACE, false)) {
        Serial.println("Mode save failed: storage unavailable");
        return false;
    }
    size_t written = prefs.putBool("demo", enabled);
    prefs.end();
    if (written != 1) {
        Serial.println("Mode save failed");
        return false;
    }
    Serial.println(enabled ? "Demo mode saved for restart" : "Live mode saved for restart");
    return true;
}
