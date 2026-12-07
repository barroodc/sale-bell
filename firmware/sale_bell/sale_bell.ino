#include <M5Unified.h>
#include <WiFi.h>
#include "secrets.h"

// Keep track of dashboard activity
int salesTotal = 0;
int offerCount = 0;
int messageCount = 0;
int eventCount = 0;

bool isMuted = false;

String latestActivity = "No activity yet";
String latestDetails = "Waiting for an event";

// Keep track of the Wi-Fi connection
String wifiStatus = "Connecting to Wi-Fi...";
unsigned long wifiStartTime = 0;
unsigned long lastWifiCheck = 0;

// Store screen dimensions
int screenWidth;
int screenHeight;

// Store button positions and sizes
int eventButtonX;
int muteButtonX;
int buttonY;
int buttonWidth;
int buttonHeight = 80;

// Store our colors
uint16_t cream;
uint16_t pink;
uint16_t darkPink;
uint16_t green;
uint16_t lightPink;
uint16_t lightGreen;
uint16_t lightGold;

// Notification sounds
void playSaleSound() {
    M5.Speaker.tone(523, 120);
    delay(150);
    M5.Speaker.tone(659, 120);
    delay(150);
    M5.Speaker.tone(784, 250);
}

void playOfferSound() {
    M5.Speaker.tone(587, 150);
    delay(180);
    M5.Speaker.tone(698, 200);
}

void playMessageSound() {
    M5.Speaker.tone(440, 100);
}

// Draw a card containing a label and value
void drawMetricCard(int x, int y, int width,
                    int height, uint16_t color,
                    String label, String value) {

    M5.Display.fillRoundRect(
        x, y, width, height, 20, color
    );

    M5.Display.setTextColor(darkPink);

    M5.Display.setTextSize(3);
    M5.Display.drawCenterString(
        label, x + width / 2, y + 25
    );

    M5.Display.setTextSize(5);
    M5.Display.drawCenterString(
        value, x + width / 2, y + 85
    );
}

void connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);

    wifiStartTime = millis();

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

void drawWiFiStatus() {
    // Clear the previous status message
    M5.Display.fillRect(
        0, buttonY - 65, screenWidth, 55, cream
    );

    // Choose the text color
    if (wifiStatus == "Wi-Fi connected") {
        M5.Display.setTextColor(green);
    } else {
        M5.Display.setTextColor(darkPink);
    }

    M5.Display.setTextSize(2);

    // Display the current connection status
    M5.Display.drawCenterString(
        wifiStatus, screenWidth / 2, buttonY - 45
    );
}

void updateWiFiStatus() {
    // Only check every 500 milliseconds
    if (millis() - lastWifiCheck < 500) {
        return;
    }

    lastWifiCheck = millis();

    String newStatus;

    // Check whether Wi-Fi is connected
    if (WiFi.status() == WL_CONNECTED) {
        newStatus = "Wi-Fi connected";
    } else if (millis() - wifiStartTime < 20000) {
        newStatus = "Connecting to Wi-Fi...";
    } else {
        newStatus = "Wi-Fi disconnected";
    }

    // Only update the screen if the status changes
    if (newStatus != wifiStatus) {
        wifiStatus = newStatus;
        drawWiFiStatus();
    }
}

// Draw the entire dashboard
void drawDashboard() {
    M5.Display.fillScreen(cream);

    // Draw the header
    M5.Display.fillRect(0, 0, screenWidth, 80, pink);

    M5.Display.setTextColor(darkPink);
    M5.Display.setTextSize(4);
    M5.Display.drawCenterString(
        "The Sale Bell", screenWidth / 2, 20
    );

    M5.Display.setTextSize(2);
    M5.Display.drawCenterString(
        "Today's activity - Demo mode",
        screenWidth / 2, 105
    );

    // Calculate the size of each activity card
    int margin = 30;
    int gap = 20;
    int cardWidth = (screenWidth - margin * 2 - gap * 2) / 3;

    // Draw the three activity cards
    drawMetricCard(
        margin, 155, cardWidth, 160,
        lightPink, "Sales",
        "$" + String(salesTotal)
    );

    drawMetricCard(
        margin + cardWidth + gap,
        155, cardWidth, 160,
        lightGold, "Offers",
        String(offerCount)
    );

    drawMetricCard(
        margin + (cardWidth + gap) * 2,
        155, cardWidth, 160,
        lightGreen, "Messages",
        String(messageCount)
    );

    // Draw the latest activity area
    M5.Display.fillRoundRect(
        margin, 345, screenWidth - margin * 2,
        170, 20, M5.Display.color565(255, 255, 255)
    );

    M5.Display.setTextSize(2);
    M5.Display.drawCenterString(
        "Latest activity", screenWidth / 2, 365
    );

    M5.Display.setTextSize(4);
    M5.Display.drawCenterString(
        latestActivity, screenWidth / 2, 400
    );

    M5.Display.setTextSize(2);
    M5.Display.drawCenterString(
        latestDetails, screenWidth / 2, 460
    );

    // Draw the simulate event button
    M5.Display.fillRoundRect(
        eventButtonX, buttonY,
        buttonWidth, buttonHeight, 20, pink
    );

    M5.Display.setTextSize(3);
    M5.Display.drawCenterString(
        "Simulate event",
        eventButtonX + buttonWidth / 2,
        buttonY + 28
    );

    // Draw the mute button
    uint16_t muteColor = isMuted
        ? M5.Display.color565(221, 212, 212)
        : lightGreen;

    M5.Display.fillRoundRect(
        muteButtonX, buttonY,
        buttonWidth, buttonHeight, 20, muteColor
    );

    M5.Display.drawCenterString(
        isMuted ? "Sound: OFF" : "Sound: ON",
        muteButtonX + buttonWidth / 2,
        buttonY + 28
    );

    drawWiFiStatus();
}

// Generate a fake marketplace event
void simulateEvent() {
    int eventType = eventCount % 3;
    eventCount++;

    if (eventType == 0) {
        salesTotal += 45;
        latestActivity = "New Poshmark sale";
        latestDetails = "Vintage Denim Jacket - $45";

    } else if (eventType == 1) {
        offerCount++;
        latestActivity = "New Depop offer";
        latestDetails = "Black Shoulder Bag - $32";

    } else {
        messageCount++;
        latestActivity = "New Vinted message";
        latestDetails = "You received a new message";
    }

    drawDashboard();

    // Only play sounds when unmuted
    if (!isMuted) {
        if (eventType == 0) {
            playSaleSound();
        } else if (eventType == 1) {
            playOfferSound();
        } else {
            playMessageSound();
        }
    }
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);

    M5.Speaker.setVolume(64);
    M5.Display.setRotation(1);

    screenWidth = M5.Display.width();
    screenHeight = M5.Display.height();

    // Create our color palette
    cream = M5.Display.color565(255, 245, 233);
    pink = M5.Display.color565(233, 188, 203);
    darkPink = M5.Display.color565(128, 86, 106);
    green = M5.Display.color565(99, 134, 106);
    lightPink = M5.Display.color565(241, 214, 223);
    lightGreen = M5.Display.color565(213, 230, 212);
    lightGold = M5.Display.color565(243, 228, 206);

    // Position the buttons near the bottom
    buttonWidth = (screenWidth - 80) / 2;
    buttonY = screenHeight - 110;
    eventButtonX = 30;
    muteButtonX = eventButtonX + buttonWidth + 20;

    drawDashboard();
    connectWiFi();
}

void loop() {
    M5.update();
    updateWiFiStatus();

    auto touch = M5.Touch.getDetail();

    if (touch.wasPressed()) {

        // Check if the simulate event button was pressed
        if (touch.x >= eventButtonX &&
            touch.x < eventButtonX + buttonWidth &&
            touch.y >= buttonY &&
            touch.y < buttonY + buttonHeight) {

            simulateEvent();
        }

        // Check if the mute button was pressed
        else if (touch.x >= muteButtonX &&
                 touch.x < muteButtonX + buttonWidth &&
                 touch.y >= buttonY &&
                 touch.y < buttonY + buttonHeight) {

            isMuted = !isMuted;

            if (isMuted) {
                M5.Speaker.stop();
            }

            drawDashboard();
        }
    }

    delay(10);
}