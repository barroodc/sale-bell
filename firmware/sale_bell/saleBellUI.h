#pragma once
#include <Arduino.h>

namespace UI {
enum class Text { Small, Body, Label, Title, Big, Hero };
enum class Align { Left, Center, Right };
enum class Icon { Home, Inbox, Closet, Chart, Settings, Bell, Coin, Tag, Offer, Message, Trophy, Moon, Wifi, Volume, Check };

uint16_t cream();
uint16_t paper();
uint16_t blush();
uint16_t paleBlush();
uint16_t mauve();
uint16_t ink();
uint16_t muted();
uint16_t sage();
uint16_t darkSage();
uint16_t gold();
uint16_t darkGold();
uint16_t line();
uint16_t white();

bool hit(int x, int y, int left, int top, int width, int height);
void card(int x, int y, int w, int h, uint16_t fill, bool border = false);
void text(const String& value, int x, int y, Text size, uint16_t color, int maxWidth,
          Align align = Align::Left);
void button(const String& label, int x, int y, int w, int h, bool primary = false);
void icon(Icon kind, int centerX, int centerY, int size, uint16_t color);
// For the existing closet and Wi-Fi drawing helpers: preserve the caller's color.
void legacyCenter(String value, int x, int y, int size, int maxWidth);
}
