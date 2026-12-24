#pragma once

#include <Arduino.h>
#include "marketplaceEvent.h"

constexpr const char* SALE_BELL_TIME_ZONE =
    "EST5EDT,M3.2.0,M11.1.0";

struct SalesReport {
    bool clockReady = false;

    int64_t todayCents = 0;
    int64_t weekCents = 0;
    int64_t monthCents = 0;
    int64_t lifetimeCents = 0;

    int64_t bestSaleCents = 0;
    int64_t bestDayCents = 0;
    int64_t bestWeekCents = 0;
    int64_t bestMonthCents = 0;

    int64_t weekByPlatform[4] = {};
    int64_t monthByPlatform[4] = {};

    unsigned int saleCount = 0;
    unsigned int weekSaleCount = 0;
    unsigned int monthSaleCount = 0;
    unsigned int currentStreak = 0;
    int64_t weekDailyCents[7] = {};
    int64_t monthDailyCents[31] = {};
    int monthDays = 0;
};

void initializeReports();

void recordReportEvent(const MarketplaceEvent& event);

// Record a temporary, on-device Demo Mode sale (never written to storage).
void recordPreviewSale(const MarketplaceEvent& event);

SalesReport getSalesReport();

void printSalesReport();

String formatEventLocalTime(const String& timestamp);
