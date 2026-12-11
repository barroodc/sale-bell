#pragma once

#include "marketplaceEvent.h"

bool initializeStorage();
bool hasSavedMarketplaceEvent(const MarketplaceEvent& event);
bool saveMarketplaceEvent(const MarketplaceEvent& event);
void restoreMarketplaceEvents(void (*handler)(MarketplaceEvent));