#include <M5Unified.h>
#include "saleBellNavigation.h"

static SaleBellScreen currentScreen = SaleBellScreen::Home;

static constexpr int NAV_HEIGHT = 80;
static constexpr int SCREEN_COUNT = 4;

static const char* SCREEN_LABELS[] = {
    "Home",
    "Activity",
    "Reports",
    "Records"
};

SaleBellScreen getCurrentScreen() {
    return currentScreen;
}

void drawNavigationBar() {

    int width = M5.Display.width();
    int height = M5.Display.height();

    int navY = height - NAV_HEIGHT;

    uint16_t cream = M5.Display.color565(255, 248, 242);
    uint16_t pink = M5.Display.color565(246, 221, 228);
    uint16_t mauve = M5.Display.color565(110, 75, 91);

    M5.Display.fillRect(
        0, navY, width, NAV_HEIGHT, cream
    );

    for (int i = 0; i < SCREEN_COUNT; i++) {

        int left = i * width / SCREEN_COUNT;
        int right = (i + 1) * width / SCREEN_COUNT;
        int buttonWidth = right - left;

        bool isSelected =
            static_cast<int>(currentScreen) == i;

        M5.Display.fillRoundRect(
            left + 8,
            navY + 8,
            buttonWidth - 16,
            NAV_HEIGHT - 16,
            12,
            isSelected ? pink : cream
        );

        M5.Display.setTextColor(mauve);
        M5.Display.setTextSize(2);

        int textWidth =
            M5.Display.textWidth(SCREEN_LABELS[i]);

        M5.Display.setCursor(
            left + (buttonWidth - textWidth) / 2,
            navY + 30
        );

        M5.Display.print(SCREEN_LABELS[i]);
    }
}

bool handleNavigationTap(int x, int y) {

    int width = M5.Display.width();
    int height = M5.Display.height();

    if (x < 0 || x >= width ||
        y < height - NAV_HEIGHT ||
        y >= height) {

        return false;
    }

    int selectedIndex = x * SCREEN_COUNT / width;

    currentScreen =
        static_cast<SaleBellScreen>(selectedIndex);

    return true;
}