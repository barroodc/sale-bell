#pragma once
#include <Arduino.h>

enum class SaleBellScreen {
    Home,
    Activity,
    Reports,
    Records,
    Settings
};

SaleBellScreen getCurrentScreen();
void drawNavigationBar();
bool handleNavigationTap(int x, int y);