#include <M5Unified.h>
#include "sounds.h"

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