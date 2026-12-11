#include <M5Unified.h>
#include "sounds.h"
#include "saleBellNetwork.h"
#include "saleBellCloud.h"
#include "marketplaceEvent.h"
#include "saleBellStorage.h"
#include "saleBellMode.h"

// Keep track of dashboard activity
int salesTotalCents = 0;
int offerCount = 0;
int messageCount = 0;
int eventCount = 0;

bool isMuted = false;
bool isRestoringHistory = false;

String latestActivity = "No activity yet";
String latestDetails = "Waiting for an event";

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

void drawWiFiStatus() {

    const String& wifiStatus = getWiFiStatus();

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
        (SALE_BELL_DEMO_MODE
    ? "Demo activity"
    : "Live setup required"),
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
        "$" + String(salesTotalCents / 100.0, 2)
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

void handleMarketplaceEvent(MarketplaceEvent event) {

    if (event.type == "sale") {
        salesTotalCents += event.amountCents;
    } else if (event.type == "offer") {
        offerCount++;
    } else if (event.type == "message") {
        messageCount++;
    } else {
        return;
    }

    latestActivity = String("New ") + event.platform + " " + event.type;

    if (event.type == "sale" || event.type == "offer") {
    latestDetails = event.itemName + " - $" + String(event.amountCents / 100.0, 2);
    } else {
    latestDetails = "You received a new message";
    }

    if (isRestoringHistory) {
    return;
    }

    drawDashboard();

    if (!isMuted) {
        if (event.type == "sale") {
            playSaleSound();
        } else if (event.type == "offer") {
            playOfferSound();
        } else if (event.type == "message") {
            playMessageSound();
        }
    }
}

//Generate fake marketplace event
void simulateEvent() {

    if (!SALE_BELL_DEMO_MODE) {
    return;
    }

    int eventType = eventCount % 4;
    eventCount++;

    String eventId = "evt-" + String(eventCount);

    if (eventType == 0) {
        MarketplaceEvent event = {
            eventId,
            "poshmark",
            "sale",
            "Vintage Denim Jacket",
            4500
        };

        handleMarketplaceEvent(event);

    } else if (eventType == 1) {
        MarketplaceEvent event = {
            eventId,
            "depop",
            "offer",
            "Black Shoulder Bag",
            3200
        };

        handleMarketplaceEvent(event);

    } else if (eventType == 2) {
        MarketplaceEvent event = {
            eventId,
            "vinted",
            "message",
            "",
            0
        };

        handleMarketplaceEvent(event);

    } else {
        MarketplaceEvent event = {
            eventId,
            "ebay",
            "sale",
            "Vintage Leather Jacket",
            6500
        };

        handleMarketplaceEvent(event);
    }
}

void handleCloudMarketplaceEvent(MarketplaceEvent event) {

    // Our current cloud feed contains test events only
    if (!SALE_BELL_DEMO_MODE) {
        Serial.println("Test cloud event ignored in live mode");
        return;
    }

    if (hasSavedMarketplaceEvent(event)) {
        Serial.println("Duplicate marketplace event ignored");
        return;
    }

    if (!saveMarketplaceEvent(event)) {
        Serial.println("Cloud event could not be saved");
        return;
    }

    handleMarketplaceEvent(event);
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);

    Serial.begin(115200);


    if (initializeStorage()) {
    isRestoringHistory = true;

    restoreMarketplaceEvents(handleMarketplaceEvent);

    isRestoringHistory = false;
    }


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
    setupCloud(handleCloudMarketplaceEvent);
}

void loop() {
    M5.update();

    if (updateWiFiStatus()) {
        drawWiFiStatus();
    }

    updateCloud();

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