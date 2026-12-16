#pragma once
#include "saleBellSettings.h"

// Settings must be loaded before selecting the history file.
inline bool isDemoMode() {
    return getSettings().demoMode;
}
