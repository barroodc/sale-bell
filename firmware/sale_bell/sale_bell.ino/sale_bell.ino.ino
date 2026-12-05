#include <M5Unified.h>

void setup() {
    // Get the default device settings
    auto cfg = M5.config();

    // Start the Tab5 hardware
    M5.begin(cfg);

    // Set the screen orientation
    M5.Display.setRotation(1);

    // Set the text size
    M5.Display.setTextSize(3);

    // Display our first message
    M5.Display.println("The Sale Bell");
}

void loop() {
    M5.update();
    delay(10);
}
