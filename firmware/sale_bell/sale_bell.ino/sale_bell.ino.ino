#include <M5Unified.h>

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

    // Get the screen dimensions
    int width = M5.Display.width();
    int height = M5.Display.height();

    // Set the background color
    M5.Display.fillScreen(cream);

    // Draw pink bars at the top and bottom
    M5.Display.fillRect(0, 0, width, 40, pink);
    M5.Display.fillRect(0, height - 40, width, 40, pink);

    // Display the title
    M5.Display.setTextColor(darkPink);
    M5.Display.setTextSize(5);
    M5.Display.drawCenterString(
        "The Sale Bell", width / 2, height / 2 - 80
    );

    // Display the subtitle
    M5.Display.setTextSize(2);
    M5.Display.drawCenterString(
        "Your little marketplace companion",
        width / 2, height / 2
    );

    // Display the device status
    M5.Display.setTextColor(green);
    M5.Display.drawCenterString(
        "Device initialized", width / 2, height / 2 + 60
    );
}

void loop() {
    M5.update();
    delay(10);
}