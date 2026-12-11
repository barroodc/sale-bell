#pragma once

#include <Arduino.h>

struct MarketplaceEvent {
    String id;
    String platform;
    String type;
    String itemName;
    int amountCents;
    String timestamp;
};