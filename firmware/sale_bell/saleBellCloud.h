#pragma once

#include "marketplaceEvent.h"

// True means saved, already saved, or intentionally ignored. False means retry.
void setupCloud(bool (*handler)(MarketplaceEvent, bool recovered));
void updateCloud();
void resetCloudConnection();