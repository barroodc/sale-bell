#pragma once

#include "marketplaceEvent.h"

void setupCloud(void (*handler)(MarketplaceEvent));
void updateCloud();