#include <M5Unified.h>
#include <Preferences.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include "saleBellCloset.h"
#include "saleBellMode.h"

// Shared UI helpers from sale_bell.ino.
void drawHeader(const String& title);
void drawFittedText(String value, int x, int y, int textSize, int maxWidth);

namespace {
constexpr int MAX_ITEMS = 20;
constexpr int NAME_LIMIT = 40;
constexpr int PAGE_SIZE = 5;
constexpr uint32_t MAGIC = 0x53424331u;
constexpr int64_t REFRESH_SECONDS = 7LL * 24 * 60 * 60;
constexpr int64_t CLOCK_MIN = 1735689600LL;
const char* const PLATFORMS[] = {"Poshmark", "Depop", "Vinted", "eBay"};
const char* const KEY_ROWS[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM-."};

struct Listing {
    char name[NAME_LIMIT + 1];
    uint8_t activeMask;
    int8_t soldPlatform; // -1 = unsold; otherwise platform index
    int64_t refreshedAt[4];
};
struct ClosetData {
    uint32_t magic;
    uint8_t count;
    Listing items[MAX_ITEMS];
};

ClosetData data{};
bool ready = false;
const char* storageKey = nullptr;
enum class View { List, Edit, Keyboard };
View view = View::List;
int page = 0;
int selected = -1;
int confirmSold = -1;
bool confirmRemove = false;
String draft;
String notice;

uint16_t mauve() { return M5.Display.color565(128, 86, 106); }
uint16_t blush() { return M5.Display.color565(241, 214, 223); }
uint16_t sage() { return M5.Display.color565(213, 230, 212); }
uint16_t gold() { return M5.Display.color565(243, 228, 206); }
uint16_t paper() { return M5.Display.color565(255, 255, 255); }
int width() { return M5.Display.width(); }
int64_t now() { return static_cast<int64_t>(time(nullptr)); }
bool clockReady() { return now() >= CLOCK_MIN; }
uint8_t platformBit(int p) { return static_cast<uint8_t>(1u << p); }
bool active(const Listing& item, int p) { return (item.activeMask & platformBit(p)) != 0; }
int countBits(uint8_t mask) {
    int result = 0;
    for (int p = 0; p < 4; p++) if (mask & platformBit(p)) result++;
    return result;
}
bool due(const Listing& item, int p) {
    if (item.soldPlatform >= 0 || !active(item, p) || !clockReady()) return false;
    // Unknown or future timestamps require manual confirmation.
    return item.refreshedAt[p] < CLOCK_MIN || item.refreshedAt[p] > now() ||
           now() - item.refreshedAt[p] >= REFRESH_SECONDS;
}
int dueCount(const Listing& item) {
    int result = 0;
    for (int p = 0; p < 4; p++) if (due(item, p)) result++;
    return result;
}

bool validData(const ClosetData& candidate) {
    if (candidate.magic != MAGIC || candidate.count > MAX_ITEMS) return false;
    for (int i = 0; i < candidate.count; i++) {
        const Listing& item = candidate.items[i];
        if (item.name[0] == '\0' || !memchr(item.name, '\0', sizeof(item.name)) ||
            (item.activeMask & 0xF0u) || item.soldPlatform < -1 || item.soldPlatform > 3) return false;
        if (item.soldPlatform >= 0 && active(item, item.soldPlatform)) return false;
    }
    return true;
}

// Do not change the in-memory state unless the NVS write succeeds.
bool commit(const ClosetData& candidate) {
    if (!ready || !validData(candidate)) {
        notice = "Closet storage unavailable";
        return false;
    }
    Preferences prefs;
    if (!prefs.begin("sb-closet", false)) {
        notice = "Could not open closet storage";
        return false;
    }
    size_t written = prefs.putBytes(storageKey, &candidate, sizeof(candidate));
    prefs.end();
    if (written != sizeof(candidate)) {
        notice = "Save failed - try again";
        Serial.println("Closet save failed");
        return false;
    }
    data = candidate;
    notice = "Saved";
    Serial.println("Closet saved");
    return true;
}

bool inside(int x, int y, int left, int top, int w, int h) {
    return x >= left && x < left + w && y >= top && y < top + h;
}
void text(const String& value, int x, int y, int size, int maxWidth) {
    M5.Display.setTextColor(mauve());
    drawFittedText(value, x, y, size, maxWidth);
}
void button(const String& label, int x, int y, int w, int h, uint16_t color, int size = 3) {
    M5.Display.fillRoundRect(x, y, w, h, 12, color);
    text(label, x + w / 2, y + (h - 8 * size) / 2, size, w - 14);
}
void footer(const String& fallback) {
    text(notice.length() ? notice : fallback, width() / 2, 615, 2, width() - 60);
}
String summary(const Listing& item) {
    if (item.soldPlatform >= 0) {
        return item.activeMask ? String("Delist on ") + String(countBits(item.activeMask)) + " marketplace(s)"
                               : String("Sold - delisting complete");
    }
    if (!item.activeMask) return "Not listed yet";
    if (!clockReady()) return String(countBits(item.activeMask)) + " listed | Waiting for clock";
    return String(countBits(item.activeMask)) + " listed | " + String(dueCount(item)) + " refresh due";
}

void drawList() {
    drawHeader("Closet Manager");
    int w = width();
    int pending = 0, refresh = 0;
    for (int i = 0; i < data.count; i++) {
        if (data.items[i].soldPlatform >= 0) pending += countBits(data.items[i].activeMask);
        else refresh += dueCount(data.items[i]);
    }
    button("+ Add item", w - 280, 140, 250, 62, data.count < MAX_ITEMS ? blush() : gold());
    text(String(data.count) + "/" + String(MAX_ITEMS) + " items | " + String(pending) + " delist pending",
         (w - 300) / 2, 145, 3, w - 330);
    text(clockReady() ? String(refresh) + " listing(s) due for refresh" : String("Refresh reminders need clock sync"),
         (w - 300) / 2, 176, 2, w - 330);
    if (!data.count) text("Add an item to track where it is listed", w / 2, 350, 3, w - 60);
    for (int r = 0; r < PAGE_SIZE; r++) {
        int i = page * PAGE_SIZE + r;
        if (i >= data.count) break;
        const Listing& item = data.items[i];
        int y = 215 + r * 68;
        M5.Display.fillRoundRect(30, y, w - 60, 62, 12,
            (item.soldPlatform >= 0 && item.activeMask) || dueCount(item) ? gold() : paper());
        text(String(item.name), w / 4, y + 18, 3, w / 2 - 60);
        text(summary(item), w * 3 / 4, y + 21, 2, w / 2 - 60);
    }
    int pages = data.count ? (data.count + PAGE_SIZE - 1) / PAGE_SIZE : 1;
    button("Previous", 30, 565, 220, 42, page > 0 ? blush() : paper(), 2);
    button("Next", w - 250, 565, 220, 42, page + 1 < pages ? blush() : paper(), 2);
    text(String(page + 1) + " / " + String(pages), w / 2, 579, 2, 200);
    footer("Manual tracking - no marketplace changes are sent");
}

void drawKeyboard() {
    drawHeader("Add Closet Item");
    int w = width();
    text("Enter item name (40 characters max)", w / 2, 145, 3, w - 60);
    M5.Display.fillRoundRect(30, 185, w - 60, 65, 12, paper());
    text(draft.length() ? draft : String("Type a name"), w / 2, 205, 4, w - 90);
    for (int r = 0; r < 4; r++) {
        int len = strlen(KEY_ROWS[r]);
        int kw = (w - 60) / 10;
        int left = (w - len * kw) / 2;
        for (int c = 0; c < len; c++) {
            String key;
            key += KEY_ROWS[r][c];
            button(key, left + c * kw + 3, 260 + r * 66, kw - 6, 60, paper(), 3);
        }
    }
    int bw = (w - 60) / 4;
    const char* actions[] = {"Cancel", "Space", "Backspace", "Save item"};
    for (int i = 0; i < 4; i++) button(actions[i], 30 + i * bw + 3, 535, bw - 6, 65, i == 3 ? sage() : blush());
    footer("Choose marketplaces after saving");
}

void drawEdit() {
    drawHeader("Closet Item");
    if (selected < 0 || selected >= data.count) return;
    const Listing& item = data.items[selected];
    int w = width();
    int col = (w - 60) / 4;
    text(String(item.name), w / 2, 140, 4, w - 60);
    text(item.soldPlatform >= 0 ? String("Sold on ") + PLATFORMS[item.soldPlatform] + " | Remove remaining listings manually"
                                : String("Confirm listing status and refreshes manually"),
         w / 2, 190, 2, w - 60);
    for (int p = 0; p < 4; p++) {
        int y = 225 + p * 80;
        text(PLATFORMS[p], 30 + col / 2, y + 23, 3, col - 14);
        if (item.soldPlatform >= 0) {
            if (p == item.soldPlatform) button("SOLD", 30 + col + 5, y, col * 3 - 10, 65, sage());
            else if (active(item, p)) {
                button("Delist pending", 30 + col + 5, y, col - 10, 65, gold(), 2);
                button("Confirm delisted", 30 + 2 * col + 5, y, col * 2 - 10, 65, blush(), 2);
            } else button("Not active", 30 + col + 5, y, col * 3 - 10, 65, paper(), 2);
        } else {
            button(active(item, p) ? "Listed" : "Not listed", 30 + col + 5, y, col - 10, 65,
                   active(item, p) ? sage() : paper(), 2);
            String refreshLabel = !active(item, p) ? String("--") : !clockReady() ? String("Clock pending") :
                due(item, p) ? String("Due: confirm refresh") : String("Confirm refresh");
            button(refreshLabel, 30 + 2 * col + 5, y, col - 10, 65, due(item,p) ? gold() : paper(), 2);
            button(active(item, p) ? (confirmSold == p ? "Confirm sold" : "Mark sold") : "--",
                   30 + 3 * col + 5, y, col - 10, 65, confirmSold == p ? gold() : blush(), 2);
        }
    }
    button("Back", 30, 555, 230, 52, blush(), 2);
    // Removing a tracking record must not discard an outstanding delisting checklist.
    if (!item.activeMask) button(confirmRemove ? "Confirm remove" : "Remove item", w - 290, 555, 260, 52, gold(), 2);
    footer(item.soldPlatform >= 0 && item.activeMask ? String("Delist in each marketplace app first") :
           String("Refresh interval: 7 days | Listing status is manual"));
}

bool listTap(int x, int y) {
    int w = width();
    if (inside(x,y,w-280,140,250,62)) {
        if (data.count >= MAX_ITEMS) notice = "Closet is full - remove an inactive item";
        else { draft = ""; view = View::Keyboard; }
        return true;
    }
    if (inside(x,y,30,565,220,42)) { if (page > 0) page--; return true; }
    if (inside(x,y,w-250,565,220,42)) { if ((page + 1) * PAGE_SIZE < data.count) page++; return true; }
    for (int r = 0; r < PAGE_SIZE; r++) {
        int i = page * PAGE_SIZE + r;
        if (i < data.count && inside(x,y,30,215+r*68,w-60,62)) {
            selected = i; view = View::Edit; return true;
        }
    }
    return false;
}

bool keyboardTap(int x, int y) {
    int w = width();
    for (int r = 0; r < 4; r++) {
        int len = strlen(KEY_ROWS[r]);
        int kw = (w - 60) / 10;
        int left = (w - len * kw) / 2;
        for (int c = 0; c < len; c++) if (inside(x,y,left+c*kw+3,260+r*66,kw-6,60)) {
            if (draft.length() < NAME_LIMIT) draft += KEY_ROWS[r][c];
            return true;
        }
    }
    int bw = (w - 60) / 4;
    for (int i = 0; i < 4; i++) if (inside(x,y,30+i*bw+3,535,bw-6,65)) {
        if (i == 0) { view = View::List; draft = ""; }
        else if (i == 1 && draft.length() < NAME_LIMIT) draft += ' ';
        else if (i == 2 && draft.length()) draft.remove(draft.length()-1);
        else if (i == 3) {
            draft.trim();
            if (!draft.length()) { notice = "Enter an item name first"; return true; }
            if (data.count >= MAX_ITEMS) { notice = "Closet is full"; return true; }
            ClosetData next = data;
            Listing& item = next.items[next.count];
            item = Listing{};
            draft.toCharArray(item.name, sizeof(item.name));
            item.soldPlatform = -1;
            next.count++;
            if (commit(next)) { selected = data.count - 1; page = selected / PAGE_SIZE; view = View::Edit; draft = ""; }
        }
        return true;
    }
    return false;
}

bool editTap(int x, int y) {
    if (selected < 0 || selected >= data.count) return false;
    int w = width(), col = (w - 60) / 4;
    const Listing& item = data.items[selected];
    if (inside(x,y,30,555,230,52)) { view = View::List; confirmSold = -1; confirmRemove = false; return true; }
    if (!item.activeMask && inside(x,y,w-290,555,260,52)) {
        confirmSold = -1;
        if (!confirmRemove) { confirmRemove = true; return true; }
        confirmRemove = false;
        ClosetData next = data;
        for (int i = selected; i < next.count - 1; i++) next.items[i] = next.items[i+1];
        next.count--;
        next.items[next.count] = Listing{};
        if (commit(next)) { if (page * PAGE_SIZE >= data.count && page > 0) page--; selected = -1; view = View::List; }
        return true;
    }
    confirmRemove = false;
    for (int p = 0; p < 4; p++) {
        int top = 225 + p * 80;
        if (item.soldPlatform >= 0) {
            confirmSold = -1;
            if (active(item,p) && inside(x,y,30+2*col+5,top,2*col-10,65)) {
                ClosetData next = data;
                next.items[selected].activeMask &= static_cast<uint8_t>(~platformBit(p));
                commit(next);
                return true;
            }
        } else {
            if (active(item,p) && inside(x,y,30+3*col+5,top,col-10,65)) {
                if (confirmSold != p) { confirmSold = p; return true; }
                confirmSold = -1;
                ClosetData next = data;
                next.items[selected].soldPlatform = p;
                next.items[selected].activeMask &= static_cast<uint8_t>(~platformBit(p));
                commit(next);
                return true;
            }
            if (inside(x,y,30+col+5,top,col-10,65)) {
                confirmSold = -1;
                ClosetData next = data;
                Listing& changed = next.items[selected];
                if (active(item,p)) { changed.activeMask &= static_cast<uint8_t>(~platformBit(p)); changed.refreshedAt[p] = 0; }
                else { changed.activeMask |= platformBit(p); changed.refreshedAt[p] = 0; }
                commit(next);
                return true;
            }
            if (active(item,p) && inside(x,y,30+2*col+5,top,col-10,65)) {
                confirmSold = -1;
                if (!clockReady()) { notice = "Connect Wi-Fi and wait for clock sync"; return true; }
                ClosetData next = data;
                next.items[selected].refreshedAt[p] = now();
                commit(next);
                return true;
            }
        }
    }
    bool wasArmed = confirmSold >= 0;
    confirmSold = -1;
    return wasArmed;
}
} // namespace

void initializeCloset() {
    ready = false;
    data = ClosetData{};
    data.magic = MAGIC;
    storageKey = isDemoMode() ? "demo-v1" : "live-v1";
    Preferences prefs;
    if (!prefs.begin("sb-closet", false)) { Serial.println("Closet storage unavailable"); return; }
    if (prefs.isKey(storageKey)) {
        ClosetData saved{};
        if (prefs.getBytesLength(storageKey) != sizeof(saved) ||
            prefs.getBytes(storageKey, &saved, sizeof(saved)) != sizeof(saved) || !validData(saved)) {
            prefs.end();
            Serial.println("Closet data invalid - preserved, writes disabled");
            return;
        }
        data = saved;
    }
    prefs.end();
    ready = true;
    Serial.printf("Closet loaded: %u items (%s)\n", static_cast<unsigned>(data.count), isDemoMode() ? "DEMO" : "LIVE");
}

void resetClosetView() {
    view = View::List; selected = -1; page = 0; confirmSold = -1;
    confirmRemove = false; draft = ""; notice = "";
}
void drawClosetScreen() {
    if (!ready) {
        drawHeader("Closet Manager");
        text("Closet storage unavailable - existing data preserved", width()/2, 300, 3, width()-60);
        return;
    }
    if (view == View::List) drawList();
    else if (view == View::Keyboard) drawKeyboard();
    else drawEdit();
}
bool handleClosetTap(int x, int y) {
    if (!ready) return false;
    notice = "";
    if (view == View::List) return listTap(x,y);
    if (view == View::Keyboard) return keyboardTap(x,y);
    return editTap(x,y);
}
