#include <M5Unified.h>
#include <WiFi.h>
#include "secrets.h"

void setup() {
    // Start the device
    auto cfg = M5.config();
    M5.begin(cfg);

    M5.Display.setRotation(1);

    // Create our colors
    uint16_t cream = M5.Display.color565(255, 245, 233);
    uint16_t pink = M5.Display.color565(233, 188, 203);
    uint16_t darkPink = M5.Display.color565(128, 86, 106);
    uint16_t green = M5.Display.color565(99, 134, 106);
    uint16_t red = M5.Display.color565(180, 70, 70);

    int width = M5.Display.width();
    int height = M5.Display.height();

    // Draw the welcome screen
    M5.Display.fillScreen(cream);
    M5.Display.fillRect(0, 0, width, 40, pink);
    M5.Display.fillRect(0, height - 40, width, 40, pink);

    M5.Display.setTextColor(darkPink);
    M5.Display.setTextSize(5);
    M5.Display.drawCenterString(
        "The Sale Bell", width / 2, height / 2 - 80
    );

    M5.Display.setTextSize(2);
    M5.Display.drawCenterString(
        "Your little marketplace companion",
        width / 2, height / 2
    );

    // Start connecting to Wi-Fi
    M5.Display.drawCenterString(
        "Connecting to Wi-Fi...",
        width / 2, height / 2 + 60
    );

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    unsigned long startTime = millis();

    // Wait up to 20 seconds for a connection
    while (WiFi.status() != WL_CONNECTED &&
           millis() - startTime < 20000) {
        M5.update();
        delay(250);
    }

    // Remove the previous status message
    M5.Display.fillRect(
        0, height / 2 + 50, width, 80, cream
    );

    // Show whether the connection worked
    if (WiFi.status() == WL_CONNECTED) {
        M5.Display.setTextColor(green);
        M5.Display.drawCenterString(
            "Wi-Fi connected",
            width / 2, height / 2 + 60
        );
    } else {
        M5.Display.setTextColor(red);
        M5.Display.drawCenterString(
            "Wi-Fi connection failed",
            width / 2, height / 2 + 60
        );
    }
}

void loop() {
    M5.update();
    delay(10);
}