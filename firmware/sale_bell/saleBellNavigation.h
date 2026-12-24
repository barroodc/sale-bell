#pragma once
#include <Arduino.h>

enum class SaleBellScreen {
    Home,
    Activity,
    Reports,
    Records,
    Closet,
    Settings
};

SaleBellScreen getCurrentScreen();
void setCurrentScreen(SaleBellScreen screen);
void drawNavigationBar();
bool handleNavigationTap(int x, int y);