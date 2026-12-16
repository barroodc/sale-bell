#include <M5Unified.h>
#include "saleBellNavigation.h"

static SaleBellScreen currentScreen = SaleBellScreen::Home;
static constexpr int NAV_HEIGHT = 80;
static constexpr int SCREEN_COUNT = 6;
static const char* SCREEN_LABELS[] = {
    "Home", "Activity", "Reports", "Records", "Closet", "Settings"
};

SaleBellScreen getCurrentScreen() { return currentScreen; }

void drawNavigationBar() {
    int width = M5.Display.width();
    int height = M5.Display.height();
    int navY = height - NAV_HEIGHT;
    uint16_t cream = M5.Display.color565(255, 245, 233);
    uint16_t pink = M5.Display.color565(233, 188, 203);
    uint16_t mauve = M5.Display.color565(110, 75, 91);
    M5.Display.fillRect(0, navY, width, NAV_HEIGHT, cream);
    for (int i = 0; i < SCREEN_COUNT; i++) {
        int left = i * width / SCREEN_COUNT;
        int right = (i + 1) * width / SCREEN_COUNT;
        bool selected = static_cast<int>(currentScreen) == i;
        M5.Display.fillRoundRect(left + 8, navY + 8, right - left - 16,
                                 NAV_HEIGHT - 16, 12, selected ? pink : cream);
        M5.Display.setTextColor(mauve);
        M5.Display.setTextSize(3);
        if (M5.Display.textWidth(SCREEN_LABELS[i]) > right - left - 24) {
            M5.Display.setTextSize(2);
        }
        M5.Display.drawCenterString(SCREEN_LABELS[i], (left + right) / 2, navY + 27);
    }
}

bool handleNavigationTap(int x, int y) {
    int width = M5.Display.width();
    int height = M5.Display.height();
    if (x < 0 || x >= width || y < height - NAV_HEIGHT || y >= height) return false;
    // Match drawing boundaries even when width is not divisible by the screen count.
    for (int i = 0; i < SCREEN_COUNT; i++) {
        if (x < (i + 1) * width / SCREEN_COUNT) {
            currentScreen = static_cast<SaleBellScreen>(i);
            return true;
        }
    }
    return false;
}
