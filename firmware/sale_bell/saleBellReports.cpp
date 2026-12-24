#include "saleBellReports.h"
#include "saleBellMode.h"

#include <map>
#include <time.h>
#include <stdlib.h>
#include <stdio.h>

struct DailySales {
    int64_t totalCents = 0;
    unsigned int count = 0;
    int64_t platformCents[4] = {};

    int weekStart = 0;
    int monthKey = 0;
};

static std::map<int, DailySales> dailySales;
static int64_t lifetimeCents = 0;
static int64_t bestSaleCents = 0;
static unsigned int saleCount = 0;
// Preview sales made before the clock synchronizes are dated once it becomes ready.
// They are held only in RAM, just like all other on-device preview sales.
static DailySales undatedPreviewSales;
static unsigned int previewSaleCount = 0;

// Determine whether a year is a leap year
static bool isLeapYear(int year) {
    return year % 4 == 0 &&
        (year % 100 != 0 || year % 400 == 0);
}

static int daysInMonth(int year, int month) {
    const int days[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    if (month == 2 && isLeapYear(year)) {
        return 29;
    }

    return days[month - 1];
}

// Convert a calendar date into a unique day number
static int dayNumber(int year, int month, int day) {

    int total = 0;

    for (int y = 1970; y < year; y++) {
        total += isLeapYear(y) ? 366 : 365;
    }

    for (int m = 1; m < month; m++) {
        total += daysInMonth(year, m);
    }

    return total + day - 1;
}

// Convert our UTC timestamp into Unix time
static bool parseTimestamp(
    const String& timestamp,
    time_t& result
) {
    int year, month, day;
    int hour, minute, second;
    int consumed = 0;

    if (sscanf(
        timestamp.c_str(),
        "%4d-%2d-%2dT%2d:%2d:%2d%n",
        &year, &month, &day,
        &hour, &minute, &second,
        &consumed
    ) != 6 || consumed != 19) {
        return false;
    }

    if (year < 2000 || year > 2100 ||
        month < 1 || month > 12 ||
        day < 1 || day > daysInMonth(year, month) ||
        hour < 0 || hour > 23 ||
        minute < 0 || minute > 59 ||
        second < 0 || second > 59) {
        return false;
    }

    String suffix = timestamp.substring(consumed);

    if (suffix != "Z") {
        if (!suffix.startsWith(".") ||
            !suffix.endsWith("Z") ||
            suffix.length() < 3) {
            return false;
        }

        for (unsigned int i = 1;
             i < suffix.length() - 1; i++) {

            if (suffix[i] < '0' || suffix[i] > '9') {
                return false;
            }
        }
    }

    result = static_cast<time_t>(
        static_cast<int64_t>(
            dayNumber(year, month, day)
        ) * 86400
        + hour * 3600
        + minute * 60
        + second
    );

    return true;
}

static int getPlatformIndex(const String& platform) {

    if (platform == "poshmark") return 0;
    if (platform == "depop") return 1;
    if (platform == "vinted") return 2;
    if (platform == "ebay") return 3;

    return -1;
}

void initializeReports() {

    setenv("TZ", SALE_BELL_TIME_ZONE, 1);
    tzset();

    dailySales.clear();

    lifetimeCents = 0;
    bestSaleCents = 0;
    saleCount = 0;
    undatedPreviewSales = DailySales{};
    previewSaleCount = 0;
}

// Add a sale to a day's totals and to the session lifetime counters.
static void addSaleToDaily(DailySales& daily, const MarketplaceEvent& event, int platformIndex) {
    daily.totalCents += event.amountCents;
    daily.count++;
    daily.platformCents[platformIndex] += event.amountCents;
    lifetimeCents += event.amountCents;
    saleCount++;

    if (event.amountCents > bestSaleCents) {
        bestSaleCents = event.amountCents;
    }
}

static DailySales& salesForDate(const struct tm& localDate) {
    int year = localDate.tm_year + 1900;
    int month = localDate.tm_mon + 1;
    int day = dayNumber(year, month, localDate.tm_mday);
    DailySales& daily = dailySales[day];
    daily.weekStart = day - ((localDate.tm_wday + 6) % 7); // Monday
    daily.monthKey = year * 100 + month;
    return daily;
}

void recordReportEvent(const MarketplaceEvent& event) {
    if (event.type != "sale" || event.amountCents < 0) return;
    int platformIndex = getPlatformIndex(event.platform);
    if (platformIndex == -1) return;

    time_t timestamp;
    if (!parseTimestamp(event.timestamp, timestamp)) {
        Serial.println("Invalid report timestamp");
        return;
    }
    struct tm localDate = {};
    if (!localtime_r(&timestamp, &localDate)) return;
    addSaleToDaily(salesForDate(localDate), event, platformIndex);
}

void recordPreviewSale(const MarketplaceEvent& event) {
    // Live Mode cannot accept on-device simulation. Mode changes restart the
    // device, which also discards these temporary totals.
    if (!isDemoMode() || event.type != "sale" || event.amountCents < 0) return;
    int platformIndex = getPlatformIndex(event.platform);
    if (platformIndex == -1) return;

    time_t now = time(nullptr);
    struct tm localDate = {};
    if (now >= 1735689600 && localtime_r(&now, &localDate)) {
        addSaleToDaily(salesForDate(localDate), event, platformIndex);
    } else {
        addSaleToDaily(undatedPreviewSales, event, platformIndex);
    }
    previewSaleCount++;
}

SalesReport getSalesReport() {

    SalesReport report;

    report.lifetimeCents = lifetimeCents;
    report.bestSaleCents = bestSaleCents;
    report.saleCount = saleCount;

    std::map<int, int64_t> weeklyTotals;
    std::map<int, int64_t> monthlyTotals;

    time_t now = time(nullptr);
    struct tm currentDate = {};

    report.clockReady =
        now >= 1735689600 &&
        localtime_r(&now, &currentDate) != nullptr;

    int today = 0;
    int currentWeek = 0;
    int currentMonth = 0;
    int monthStart = 0;

    if (report.clockReady) {
        if (undatedPreviewSales.count > 0) {
            // Assign clockless preview sales to the first synchronized local day.
            // Lifetime totals were already counted, so only merge daily totals.
            DailySales& daily = salesForDate(currentDate);
            daily.totalCents += undatedPreviewSales.totalCents;
            daily.count += undatedPreviewSales.count;
            for (int i = 0; i < 4; i++) {
                daily.platformCents[i] += undatedPreviewSales.platformCents[i];
            }
            undatedPreviewSales = DailySales{};
        }

        today = dayNumber(
            currentDate.tm_year + 1900,
            currentDate.tm_mon + 1,
            currentDate.tm_mday
        );

        currentWeek = today -
            ((currentDate.tm_wday + 6) % 7);

        currentMonth =
            (currentDate.tm_year + 1900) * 100
            + currentDate.tm_mon + 1;
        monthStart = dayNumber(currentDate.tm_year + 1900, currentDate.tm_mon + 1, 1);
        report.monthDays = daysInMonth(currentDate.tm_year + 1900, currentDate.tm_mon + 1);
        int streakDay = today;
        if (!dailySales.count(streakDay)) streakDay--;
        while (dailySales.count(streakDay) && dailySales.at(streakDay).count > 0) {
            report.currentStreak++;
            streakDay--;
        }
    }

    for (const auto& entry : dailySales) {

        int day = entry.first;
        const DailySales& daily = entry.second;

        weeklyTotals[daily.weekStart] += daily.totalCents;
        monthlyTotals[daily.monthKey] += daily.totalCents;

        if (daily.totalCents > report.bestDayCents) {
            report.bestDayCents = daily.totalCents;
        }

        if (!report.clockReady) continue;

        if (day == today) {
            report.todayCents += daily.totalCents;
        }

        if (daily.weekStart == currentWeek) {

            report.weekCents += daily.totalCents;
            report.weekSaleCount += daily.count;
            int index = day - currentWeek;
            if (index >= 0 && index < 7) report.weekDailyCents[index] += daily.totalCents;

            for (int i = 0; i < 4; i++) {
                report.weekByPlatform[i] +=
                    daily.platformCents[i];
            }
        }

        if (daily.monthKey == currentMonth) {

            report.monthCents += daily.totalCents;
            report.monthSaleCount += daily.count;
            int index = day - monthStart;
            if (index >= 0 && index < 31) report.monthDailyCents[index] += daily.totalCents;

            for (int i = 0; i < 4; i++) {
                report.monthByPlatform[i] +=
                    daily.platformCents[i];
            }
        }
    }

    for (const auto& entry : weeklyTotals) {
        if (entry.second > report.bestWeekCents) {
            report.bestWeekCents = entry.second;
        }
    }

    for (const auto& entry : monthlyTotals) {
        if (entry.second > report.bestMonthCents) {
            report.bestMonthCents = entry.second;
        }
    }

    return report;
}

void printSalesReport() {

    SalesReport report = getSalesReport();

    Serial.println("\n--- SALES REPORT ---");
    if (previewSaleCount > 0) {
        Serial.println("DEMO: includes temporary preview sales (not saved)");
    }

    if (report.clockReady) {

        Serial.printf(
            "Today: $%.2f\n",
            report.todayCents / 100.0
        );

        Serial.printf(
            "This week: $%.2f\n",
            report.weekCents / 100.0
        );

        Serial.printf(
            "This month: $%.2f\n",
            report.monthCents / 100.0
        );

    } else {
        Serial.println("Waiting for clock synchronization");
    }

    Serial.printf(
        "Lifetime: $%.2f\n",
        report.lifetimeCents / 100.0
    );

    Serial.printf(
        "Best sale: $%.2f\n",
        report.bestSaleCents / 100.0
    );

    Serial.printf(
        "Best day: $%.2f\n",
        report.bestDayCents / 100.0
    );

    Serial.printf(
        "Best week: $%.2f\n",
        report.bestWeekCents / 100.0
    );

    Serial.printf(
        "Best month: $%.2f\n",
        report.bestMonthCents / 100.0
    );

    Serial.printf(
        "Total sales count: %u\n",
        report.saleCount
    );

    Serial.println("--------------------");
}

String formatEventLocalTime(const String& timestamp) {
    if (!timestamp.length()) return "Preview";
    time_t t;
    struct tm localDate = {};
    if (!parseTimestamp(timestamp, t) || !localtime_r(&t, &localDate)) return "--";
    char buffer[28] = {};
    if (!strftime(buffer, sizeof(buffer), "%b %d, %I:%M %p", &localDate)) return "--";
    return String(buffer);
}
