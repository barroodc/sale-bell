#include <M5Unified.h>

// Keep track of how many times the button is pressed
int tapCount = 0;

// Store the button's position and size
int buttonX;
int buttonY;
int buttonWidth = 300;
int buttonHeight = 100;

// Keep track of whether sounds are muted
bool isMuted = false;

// Store the mute button's position and size
int muteButtonX;
int muteButtonY;
int muteButtonWidth = 300;
int muteButtonHeight = 80;

// Store our screen colors
uint16_t cream;
uint16_t pink;
uint16_t darkPink;
uint16_t green;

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

void drawTapCount() {
    int width = M5.Display.width();

    // Erase the previous count
    M5.Display.fillRect(0, buttonY + 130, width, 60, cream);

    // Display the updated count
    M5.Display.setTextColor(green);
    M5.Display.setTextSize(3);

    String message = "Button pressed: " + String(tapCount);

    M5.Display.drawCenterString(
        message, width / 2, buttonY + 145
    );
}

void drawMuteButton() {
    uint16_t buttonColor;

    // Choose a color based on whether sound is muted
    if (isMuted) {
        buttonColor = M5.Display.color565(221, 212, 212);
    } else {
        buttonColor = M5.Display.color565(213, 230, 212);
    }

    // Draw the mute button
    M5.Display.fillRoundRect(
        muteButtonX, muteButtonY,
        muteButtonWidth, muteButtonHeight,
        20, buttonColor
    );

    M5.Display.setTextColor(darkPink);
    M5.Display.setTextSize(3);

    // Display the current sound setting
    M5.Display.drawCenterString(
        isMuted ? "Sound: OFF" : "Sound: ON",
        muteButtonX + muteButtonWidth / 2,
        muteButtonY + 28
    );
}

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);

    // Set the speaker volume
    M5.Speaker.setVolume(64);

    M5.Display.setRotation(1);

    cream = M5.Display.color565(255, 245, 233);
    pink = M5.Display.color565(233, 188, 203);
    darkPink = M5.Display.color565(128, 86, 106);
    green = M5.Display.color565(99, 134, 106);

    int width = M5.Display.width();
    int height = M5.Display.height();

    M5.Display.fillScreen(cream);

    // Draw the pink borders
    M5.Display.fillRect(0, 0, width, 40, pink);
    M5.Display.fillRect(0, height - 40, width, 40, pink);

    // Draw the title
    M5.Display.setTextColor(darkPink);
    M5.Display.setTextSize(5);
    M5.Display.drawCenterString("The Sale Bell", width / 2, 100);

    M5.Display.setTextSize(3);
    M5.Display.drawCenterString("Touchscreen Test", width / 2, 180);

    // Position the button in the center
    buttonX = (width - buttonWidth) / 2;
    buttonY = (height - buttonHeight) / 2;

    muteButtonX = (width - muteButtonWidth) / 2;
    muteButtonY = buttonY + 210;

    // Draw the button
    M5.Display.fillRoundRect(
        buttonX, buttonY,
        buttonWidth, buttonHeight,
        20, pink
    );

    M5.Display.drawCenterString(
        "Tap Me", width / 2, buttonY + 35
    );

    drawTapCount();
    drawMuteButton();
}

void loop() {
    M5.update();

    auto touch = M5.Touch.getDetail();

    if (touch.wasPressed()) {

        // Check if the Tap Me button was pressed
        if (touch.x >= buttonX &&
            touch.x < buttonX + buttonWidth &&
            touch.y >= buttonY &&
            touch.y < buttonY + buttonHeight) {

            tapCount++;
            drawTapCount();

            int soundIndex = (tapCount - 1) % 3;

            // Only play sounds when unmuted
            if (!isMuted) {
                if (soundIndex == 0) {
                    playSaleSound();
                } else if (soundIndex == 1) {
                    playOfferSound();
                } else {
                    playMessageSound();
                }
            }
        }

        // Check if the mute button was pressed
        else if (touch.x >= muteButtonX &&
                 touch.x < muteButtonX + muteButtonWidth &&
                 touch.y >= muteButtonY &&
                 touch.y < muteButtonY + muteButtonHeight) {

            // Switch between muted and unmuted
            isMuted = !isMuted;

            // Stop any sound if muted
            if (isMuted) {
                M5.Speaker.stop();
            }

            // Update the mute button
            drawMuteButton();
        }
    }

    delay(10);
}