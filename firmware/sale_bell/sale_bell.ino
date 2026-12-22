#include <M5Unified.h>
#include <time.h>
#include "sounds.h"
#include "saleBellNetwork.h"
#include "saleBellCloud.h"
#include "marketplaceEvent.h"
#include "saleBellStorage.h"
#include "saleBellMode.h"
#include "saleBellReports.h"
#include "saleBellNavigation.h"
#include "saleBellSettings.h"
#include "saleBellCloset.h"
#include "saleBellWiFiSettings.h"

// Dashboard activity
int64_t salesTotalCents = 0;
int offerCount = 0;
int messageCount = 0;
int eventCount = 0;
bool isRestoringHistory = false;
String latestActivity = "No activity yet";
String latestDetails = "Waiting for an event";

// Recent activity history
constexpr int MAX_RECENT_EVENTS = 5;
MarketplaceEvent recentEvents[MAX_RECENT_EVENTS];
int recentEventCount = 0;

// Screen dimensions and button positions
int screenWidth;
int screenHeight;
int eventButtonX;
int muteButtonX;
int buttonY;
int buttonWidth;
int buttonHeight = 80;

// Color palette
uint16_t cream, pink, darkPink, green;
uint16_t lightPink, lightGreen, lightGold, white;

String formatMoney(int64_t cents) {
    return "$" + String(cents / 100.0, 2);
}

String platformLabel(const String& platform) {
    if (platform == "poshmark") return "Poshmark";
    if (platform == "depop") return "Depop";
    if (platform == "vinted") return "Vinted";
    if (platform == "ebay") return "eBay";
    return platform;
}

void drawFittedText(String value, int x, int y,
                    int textSize, int maxWidth) {
    M5.Display.setTextSize(textSize);
    while (textSize > 1 &&
           M5.Display.textWidth(value.c_str()) > maxWidth) {
        textSize--;
        M5.Display.setTextSize(textSize);
    }
    if (M5.Display.textWidth(value.c_str()) > maxWidth) {
        while (value.length() > 0 &&
               M5.Display.textWidth((value + "...").c_str()) > maxWidth) {
            value.remove(value.length() - 1);
        }
        value += "...";
    }
    M5.Display.drawCenterString(value, x, y);
}

void drawWiFiStatus() {
    const String& wifiStatus = getWiFiStatus();
    M5.Display.fillRect(screenWidth / 2, 85,
                        screenWidth / 2, 40, cream);
    M5.Display.setTextColor(wifiStatus == "Wi-Fi connected"
                            ? green : darkPink);
    drawFittedText(wifiStatus, screenWidth * 3 / 4,
                   96, 2, screenWidth / 2 - 30);
}

void drawHeader(const String& title) {
    M5.Display.fillScreen(cream);
    M5.Display.fillRect(0, 0, screenWidth, 80, pink);
    M5.Display.setTextColor(darkPink);
    drawFittedText(title, screenWidth / 2, 20, 4, screenWidth - 60);
    String modeLabel = isDemoMode() ? "Demo activity" : "Live setup required";
    if (getSettings().workMode) modeLabel += " | Work Mode";
    drawFittedText(modeLabel, screenWidth / 4, 96, 2, screenWidth / 2 - 30);
    drawWiFiStatus();
}

void drawMetricCard(int x, int y, int width, int height,
                    uint16_t color, String label, String value) {
    M5.Display.fillRoundRect(x, y, width, height, 20, color);
    M5.Display.setTextColor(darkPink);
    drawFittedText(label, x + width / 2, y + 20, 3, width - 30);
    drawFittedText(value, x + width / 2, y + 75, 5, width - 30);
}

// HOME SCREEN
void drawDashboard() {
    drawHeader("The Sale Bell");
    int margin = 30;
    int gap = 20;
    int cardWidth = (screenWidth - margin * 2 - gap * 2) / 3;
    drawMetricCard(margin, 145, cardWidth, 160,
                   lightPink, "Sales", formatMoney(salesTotalCents));
    drawMetricCard(margin + cardWidth + gap, 145, cardWidth, 160,
                   lightGold, "Offers", String(offerCount));
    drawMetricCard(margin + (cardWidth + gap) * 2, 145, cardWidth, 160,
                   lightGreen, "Messages", String(messageCount));

    M5.Display.fillRoundRect(margin, 325, screenWidth - margin * 2,
                             buttonY - 355, 20, white);
    M5.Display.setTextColor(darkPink);
    drawFittedText("Latest activity", screenWidth / 2, 345, 2, screenWidth - 100);
    drawFittedText(latestActivity, screenWidth / 2, 380, 4, screenWidth - 100);
    drawFittedText(latestDetails, screenWidth / 2, 440, 2, screenWidth - 100);

    M5.Display.fillRoundRect(eventButtonX, buttonY, buttonWidth,
                             buttonHeight, 20, isDemoMode() ? pink : lightGold);
    drawFittedText(isDemoMode() ? "Simulate event" : "Demo disabled",
                   eventButtonX + buttonWidth / 2, buttonY + 28, 3, buttonWidth - 30);
    uint16_t muteColor = notificationsAudible() ? lightGreen
        : M5.Display.color565(221, 212, 212);
    M5.Display.fillRoundRect(muteButtonX, buttonY, buttonWidth,
                             buttonHeight, 20, muteColor);
    String soundLabel = getSettings().workMode ? "Work Mode: ON" :
        getSettings().muted ? "Sound: OFF" :
        getSettings().volumePercent == 0 ? "Volume: 0%" : "Sound: ON";
    drawFittedText(soundLabel, muteButtonX + buttonWidth / 2,
                   buttonY + 28, 3, buttonWidth - 30);
}

// REPORTS SCREEN
void drawReportsScreen() {
    drawHeader("Sales Reports");
    SalesReport report = getSalesReport();
    int margin = 30;
    int gap = 20;
    int cardWidth = (screenWidth - margin * 2 - gap) / 2;
    drawMetricCard(margin, 145, cardWidth, 145, lightPink, "This week",
                   report.clockReady ? formatMoney(report.weekCents) : "--");
    drawMetricCard(margin + cardWidth + gap, 145, cardWidth, 145, lightGreen, "This month",
                   report.clockReady ? formatMoney(report.monthCents) : "--");
    M5.Display.setTextColor(darkPink);
    drawFittedText(report.clockReady ? "Today: " + formatMoney(report.todayCents)
                                    : "Waiting for clock sync",
                   screenWidth / 4, 305, 2, screenWidth / 2 - 40);
    drawFittedText("Lifetime: " + formatMoney(report.lifetimeCents),
                   screenWidth * 3 / 4, 305, 2, screenWidth / 2 - 40);
    M5.Display.fillRoundRect(margin, 345, screenWidth - margin * 2, 250, 20, white);
    int platformX = screenWidth / 5;
    int weekX = screenWidth / 2;
    int monthX = screenWidth * 4 / 5;
    drawFittedText("Marketplace", platformX, 360, 3, screenWidth / 3 - 30);
    drawFittedText("Week", weekX, 360, 3, screenWidth / 3 - 30);
    drawFittedText("Month", monthX, 360, 3, screenWidth / 3 - 30);
    const char* platforms[] = {"Poshmark", "Depop", "Vinted", "eBay"};
    for (int i = 0; i < 4; i++) {
        int y = 408 + i * 42;
        drawFittedText(platforms[i], platformX, y, 3, screenWidth / 3 - 30);
        drawFittedText(report.clockReady ? formatMoney(report.weekByPlatform[i]) : "--",
                       weekX, y, 3, screenWidth / 3 - 30);
        drawFittedText(report.clockReady ? formatMoney(report.monthByPlatform[i]) : "--",
                       monthX, y, 3, screenWidth / 3 - 30);
    }
}

// PERSONAL BESTS SCREEN
void drawRecordsScreen() {
    drawHeader("Personal Bests");
    SalesReport report = getSalesReport();
    int margin = 30;
    int gap = 20;
    int cardWidth = (screenWidth - margin * 2 - gap) / 2;
    drawMetricCard(margin, 155, cardWidth, 160, lightPink,
                   "Biggest sale", formatMoney(report.bestSaleCents));
    drawMetricCard(margin + cardWidth + gap, 155, cardWidth, 160, lightGold,
                   "Best day", formatMoney(report.bestDayCents));
    drawMetricCard(margin, 340, cardWidth, 160, lightGreen,
                   "Best week", formatMoney(report.bestWeekCents));
    drawMetricCard(margin + cardWidth + gap, 340, cardWidth, 160, lightPink,
                   "Best month", formatMoney(report.bestMonthCents));
    M5.Display.setTextColor(darkPink);
    drawFittedText(String(report.saleCount) + " items sold", screenWidth / 2,
                   525, 3, screenWidth - 60);
    drawFittedText("Celebrate every little win.", screenWidth / 2,
                   575, 2, screenWidth - 60);
}

// Normalize UTC timestamp fractions so dates with and without milliseconds
// sort consistently, even when older events arrive during a recovery.
String sortableTimestamp(String timestamp) {
    if (timestamp.endsWith("Z")) timestamp.remove(timestamp.length() - 1);
    if (timestamp.length() == 19) timestamp += ".";
    if (timestamp.length() >= 20 && timestamp[19] == '.') {
        while (timestamp.length() < 29) timestamp += '0';
    }
    return timestamp;
}

// Keep the newest events visible, even if historical pages arrive out of order.
bool rememberActivity(const MarketplaceEvent& event, bool historical) {
    int position = 0;
    if (event.timestamp.length() > 0) {
        String key = sortableTimestamp(event.timestamp);
        while (position < recentEventCount) {
            const String& existing = recentEvents[position].timestamp;
            if (existing.length() == 0) {
                if (!historical) break;
            } else if (key.compareTo(sortableTimestamp(existing)) >= 0) {
                break;
            }
            position++;
        }
    }
    if (position >= MAX_RECENT_EVENTS) return false;
    if (recentEventCount < MAX_RECENT_EVENTS) recentEventCount++;
    for (int i = recentEventCount - 1; i > position; i--) {
        recentEvents[i] = recentEvents[i - 1];
    }
    recentEvents[position] = event;
    return position == 0;
}

// ACTIVITY SCREEN
void drawActivityScreen() {
    drawHeader("Recent Activity");
    if (recentEventCount == 0) {
        M5.Display.setTextColor(darkPink);
        drawFittedText("No marketplace activity yet", screenWidth / 2,
                       300, 3, screenWidth - 60);
        return;
    }

    int margin = 30;
    for (int i = 0; i < recentEventCount; i++) {
        const MarketplaceEvent& event = recentEvents[i];
        int y = 145 + i * 92;
        uint16_t color = event.type == "sale" ? lightPink
                       : event.type == "offer" ? lightGold : lightGreen;
        M5.Display.fillRoundRect(margin, y, screenWidth - margin * 2,
                                 80, 16, white);
        M5.Display.fillRoundRect(margin + 10, y + 10, 12, 60, 6, color);
        String label = platformLabel(event.platform) + " | " +
                       (event.type == "sale" ? "Sale" :
                        event.type == "offer" ? "Offer" : "Message");
        String details = event.type == "message"
            ? "You received a new message"
            : event.itemName + " - " + formatMoney(event.amountCents);
        M5.Display.setTextColor(darkPink);
        drawFittedText(label, screenWidth / 2, y + 8, 3, screenWidth - 120);
        drawFittedText(details, screenWidth / 2, y + 48, 2, screenWidth - 120);
    }
}

// SETTINGS SCREEN
// All hit regions are shared between drawing and touch handling.
static constexpr int SOUND_ROW_Y = 135;
static constexpr int WORK_ROW_Y = 250;
static constexpr int VOLUME_ROW_Y = 365;
static constexpr int MODE_ROW_Y = 480;
static constexpr int SETTINGS_ROW_HEIGHT = 100;
static bool modeChangeArmed = false;
static bool wifiSettingsOpen = false;

void applySoundSettings() {
    int percent = getSettings().volumePercent;
    M5.Speaker.setVolume(static_cast<uint8_t>((percent * 255 + 50) / 100));
    if (!notificationsAudible()) M5.Speaker.stop();
}

void drawSettingsScreen() {
    drawHeader("Settings");
    const auto& settings = getSettings();
    int margin = 30;
    int width = screenWidth - 2 * margin;
    int left = screenWidth / 4;
    int right = screenWidth * 3 / 4;
    M5.Display.fillRoundRect(margin, SOUND_ROW_Y, width, SETTINGS_ROW_HEIGHT, 20, white);
    M5.Display.fillRoundRect(margin, WORK_ROW_Y, width, SETTINGS_ROW_HEIGHT, 20, white);
    M5.Display.fillRoundRect(margin, VOLUME_ROW_Y, width, SETTINGS_ROW_HEIGHT, 20, white);
    M5.Display.fillRoundRect(margin, MODE_ROW_Y, width, SETTINGS_ROW_HEIGHT, 20, white);
    M5.Display.setTextColor(darkPink);
    drawFittedText("Notification sound", left, SOUND_ROW_Y + 22, 3, screenWidth / 2 - 65);
    drawFittedText("Tap to change", left, SOUND_ROW_Y + 67, 2, screenWidth / 2 - 65);
    drawFittedText("Work Mode", left, WORK_ROW_Y + 22, 3, screenWidth / 2 - 65);
    drawFittedText("Receive activity silently", left, WORK_ROW_Y + 67, 2, screenWidth / 2 - 65);
    M5.Display.fillRoundRect(screenWidth / 2 + 20, SOUND_ROW_Y + 18,
        screenWidth / 2 - 70, 74, 16, settings.muted ? lightGold : lightGreen);
    M5.Display.fillRoundRect(screenWidth / 2 + 20, WORK_ROW_Y + 18,
        screenWidth / 2 - 70, 74, 16, settings.workMode ? lightGreen : lightPink);
    drawFittedText(settings.muted ? "OFF" : "ON", right, SOUND_ROW_Y + 40, 4, screenWidth / 2 - 90);
    drawFittedText(settings.workMode ? "ON" : "OFF", right, WORK_ROW_Y + 40, 4, screenWidth / 2 - 90);
    drawFittedText("Volume", left, VOLUME_ROW_Y + 36, 3, screenWidth / 2 - 65);
    int controlLeft = screenWidth / 2 + 20;
    int controlRight = screenWidth - 50;
    int controlWidth = controlRight - controlLeft;
    int stepWidth = controlWidth / 4;
    M5.Display.fillRoundRect(controlLeft, VOLUME_ROW_Y + 18, stepWidth, 74, 16, lightPink);
    M5.Display.fillRoundRect(controlRight - stepWidth, VOLUME_ROW_Y + 18, stepWidth, 74, 16, lightPink);
    drawFittedText("-", controlLeft + stepWidth / 2, VOLUME_ROW_Y + 37, 4, stepWidth - 10);
    drawFittedText("+", controlRight - stepWidth / 2, VOLUME_ROW_Y + 37, 4, stepWidth - 10);
    drawFittedText(String(settings.volumePercent) + "%", (controlLeft + controlRight) / 2,
        VOLUME_ROW_Y + 39, 3, controlWidth - 2 * stepWidth - 10);
    drawFittedText("Data mode", left, MODE_ROW_Y + 18, 3, screenWidth / 2 - 65);
    drawFittedText("Tap twice to switch and restart", left, MODE_ROW_Y + 58, 2, screenWidth / 2 - 65);
    M5.Display.fillRoundRect(controlLeft, MODE_ROW_Y + 12,
        controlWidth, 74, 16, settings.demoMode ? lightPink : lightGreen);
    drawFittedText(modeChangeArmed ? (settings.demoMode ? "Confirm LIVE" : "Confirm DEMO") :
        (settings.demoMode ? "DEMO" : "LIVE"), right, MODE_ROW_Y + 35, 3, controlWidth - 20);
    M5.Display.fillRoundRect(margin, 590, width, 42, 12, lightPink);
    drawFittedText("Wi-Fi settings", screenWidth / 2, 602, 3, width - 30);
}

bool handleSettingsTap(int x, int y) {
    if (x < 30 || x >= screenWidth - 30) return false;
    if (y >= 590 && y < 632) {
        modeChangeArmed = false;
        wifiSettingsOpen = true;
        openWiFiSettings();
        return true;
    }
    if (y >= MODE_ROW_Y + 12 && y < MODE_ROW_Y + 86 &&
        x >= screenWidth / 2 + 20 && x < screenWidth - 50) {
        if (!modeChangeArmed) {
            modeChangeArmed = true;
            return true;
        }
        modeChangeArmed = false;
        if (!saveDemoModeForRestart(!isDemoMode())) {
            drawHeader("Mode change failed");
            M5.Display.setTextColor(darkPink);
            drawFittedText("Could not save mode. Try again.", screenWidth / 2,
                           300, 3, screenWidth - 60);
            delay(1500);
            return true;
        }
        M5.Speaker.stop();
        drawHeader("Switching mode");
        M5.Display.setTextColor(darkPink);
        drawFittedText("Restarting...", screenWidth / 2, 300, 3, screenWidth - 60);
        delay(500);
        ESP.restart();
        return true;
    }
    modeChangeArmed = false;
    if (y >= SOUND_ROW_Y && y < SOUND_ROW_Y + SETTINGS_ROW_HEIGHT) {
        setMuted(!getSettings().muted);
    } else if (y >= WORK_ROW_Y && y < WORK_ROW_Y + SETTINGS_ROW_HEIGHT) {
        setWorkMode(!getSettings().workMode);
    } else if (y >= VOLUME_ROW_Y + 18 && y < VOLUME_ROW_Y + 92) {
        int left = screenWidth / 2 + 20;
        int right = screenWidth - 50;
        int stepWidth = (right - left) / 4;
        if (x >= left && x < left + stepWidth) {
            setVolumePercent(static_cast<int>(getSettings().volumePercent) - 10);
        } else if (x >= right - stepWidth && x < right) {
            setVolumePercent(static_cast<int>(getSettings().volumePercent) + 10);
        } else return false;
    } else return false;
    applySoundSettings();
    return true;
}

// Draw only the currently selected screen
void drawCurrentScreen() {
    switch (getCurrentScreen()) {
        case SaleBellScreen::Home:
            drawDashboard();
            break;
        case SaleBellScreen::Activity:
            drawActivityScreen();
            break;
        case SaleBellScreen::Reports:
            drawReportsScreen();
            break;
        case SaleBellScreen::Records:
            drawRecordsScreen();
            break;
        case SaleBellScreen::Closet:
            drawClosetScreen();
            break;
        case SaleBellScreen::Settings:
            if (wifiSettingsOpen) drawWiFiSettings();
            else drawSettingsScreen();
            break;
    }
    drawNavigationBar();
}

void handleMarketplaceEvent(MarketplaceEvent event, bool historical) {
    if (event.type == "sale") {
        salesTotalCents += event.amountCents;
    } else if (event.type == "offer") {
        offerCount++;
    } else if (event.type == "message") {
        messageCount++;
    } else {
        return;
    }

    if (rememberActivity(event, historical)) {
        latestActivity = String("New ") + platformLabel(event.platform) + " " + event.type;
        latestDetails = event.type == "message"
            ? "You received a new message"
            : event.itemName + " - " + formatMoney(event.amountCents);
    }

    // Recovered and restored notifications are silent.
    if (isRestoringHistory || historical) return;

    drawCurrentScreen();
    if (notificationsAudible()) {
        if (event.type == "sale") playSaleSound();
        else if (event.type == "offer") playOfferSound();
        else if (event.type == "message") playMessageSound();
    }
}

// Local simulations are temporary and do not enter saved reports.
void simulateEvent() {
    if (!isDemoMode()) return;
    int eventType = eventCount % 4;
    eventCount++;
    String eventId = "evt-" + String(eventCount);
    if (eventType == 0) {
        MarketplaceEvent event = {eventId, "poshmark", "sale", "Vintage Denim Jacket", 4500, ""};
        handleMarketplaceEvent(event, false);
    } else if (eventType == 1) {
        MarketplaceEvent event = {eventId, "depop", "offer", "Black Shoulder Bag", 3200, ""};
        handleMarketplaceEvent(event, false);
    } else if (eventType == 2) {
        MarketplaceEvent event = {eventId, "vinted", "message", "", 0, ""};
        handleMarketplaceEvent(event, false);
    } else {
        MarketplaceEvent event = {eventId, "ebay", "sale", "Vintage Leather Jacket", 6500, ""};
        handleMarketplaceEvent(event, false);
    }
}

bool handleCloudMarketplaceEvent(MarketplaceEvent event, bool recovered) {
    if (hasSavedMarketplaceEvent(event)) {
        if (!recovered) Serial.println("Duplicate marketplace event ignored");
        return true;
    }
    if (!saveMarketplaceEvent(event)) {
        Serial.println("Cloud event could not be saved");
        return false;
    }
    recordReportEvent(event);
    handleMarketplaceEvent(event, recovered);
    if (recovered) {
        Serial.printf("Recovered marketplace event: %s %s\n",
                      event.platform.c_str(), event.type.c_str());
        drawCurrentScreen();
    }
    printSalesReport();
    return true;
}

void handleRestoredMarketplaceEvent(MarketplaceEvent event) {
    recordReportEvent(event);
    handleMarketplaceEvent(event, true);
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    Serial.begin(115200);
    initializeSettings();
    Serial.println(isDemoMode() ? "Active data mode: DEMO" : "Active data mode: LIVE");
    applySoundSettings();
    M5.Display.setRotation(1);
    screenWidth = M5.Display.width();
    screenHeight = M5.Display.height();

    cream = M5.Display.color565(255, 245, 233);
    pink = M5.Display.color565(233, 188, 203);
    darkPink = M5.Display.color565(128, 86, 106);
    green = M5.Display.color565(99, 134, 106);
    lightPink = M5.Display.color565(241, 214, 223);
    lightGreen = M5.Display.color565(213, 230, 212);
    lightGold = M5.Display.color565(243, 228, 206);
    white = M5.Display.color565(255, 255, 255);

    // Reserve the bottom 80 pixels for navigation.
    buttonWidth = (screenWidth - 80) / 2;
    buttonY = screenHeight - 180;
    eventButtonX = 30;
    muteButtonX = eventButtonX + buttonWidth + 20;

    initializeCloset();
    initializeReports();
    if (initializeStorage()) {
        isRestoringHistory = true;
        restoreMarketplaceEvents(handleRestoredMarketplaceEvent);
        isRestoringHistory = false;
    }
    drawCurrentScreen();
    connectWiFi();
    setupCloud(handleCloudMarketplaceEvent);
}

void loop() {
    M5.update();
    bool wifiStatusChanged = updateWiFiStatus();
    bool scanChanged = updateWiFiSettings();
    if (getCurrentScreen() == SaleBellScreen::Settings && wifiSettingsOpen) {
        if (wifiStatusChanged || scanChanged) drawCurrentScreen();
    } else if (wifiStatusChanged) {
        drawWiFiStatus();
    }
    if (!wifiChangeInProgress()) updateCloud();

    // Refresh time-based reports once the clock synchronizes and each minute.
    static bool initialReportPrinted = false;
    static time_t lastMinute = -1;
    time_t currentMinute = time(nullptr) / 60;
    if (currentMinute != lastMinute) {
        lastMinute = currentMinute;
        SalesReport report = getSalesReport();
        if (!initialReportPrinted && report.clockReady) {
            printSalesReport();
            initialReportPrinted = true;
        }
        if (getCurrentScreen() == SaleBellScreen::Reports ||
            getCurrentScreen() == SaleBellScreen::Closet) drawCurrentScreen();
    }

    auto touch = M5.Touch.getDetail();
    if (touch.wasPressed()) {
        // Navigation takes priority over all screen-specific buttons.
        if (handleNavigationTap(touch.x, touch.y)) {
            modeChangeArmed = false;
            wifiSettingsOpen = false;
            closeWiFiSettings();
            resetClosetView();
            drawCurrentScreen();
        } else if (getCurrentScreen() == SaleBellScreen::Home) {
            if (touch.x >= eventButtonX &&
                touch.x < eventButtonX + buttonWidth &&
                touch.y >= buttonY && touch.y < buttonY + buttonHeight) {
                simulateEvent();
            } else if (touch.x >= muteButtonX &&
                       touch.x < muteButtonX + buttonWidth &&
                       touch.y >= buttonY && touch.y < buttonY + buttonHeight) {
                // Work Mode is a separate override; change it only in Settings.
                if (!getSettings().workMode) {
                    setMuted(!getSettings().muted);
                    applySoundSettings();
                    drawCurrentScreen();
                }
            }
        } else if (getCurrentScreen() == SaleBellScreen::Closet) {
            if (handleClosetTap(touch.x, touch.y)) drawCurrentScreen();
        } else if (getCurrentScreen() == SaleBellScreen::Settings) {
            if (wifiSettingsOpen) {
                if (wifiSettingsBackTapped(touch.x, touch.y)) {
                    closeWiFiSettings();
                    wifiSettingsOpen = false;
                    drawCurrentScreen();
                } else if (handleWiFiSettingsTap(touch.x, touch.y)) {
                    drawCurrentScreen();
                }
            } else if (handleSettingsTap(touch.x, touch.y)) {
                drawCurrentScreen();
            }
        }
    }
    delay(10);
}
