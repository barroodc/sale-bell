#include <M5Unified.h>
#include <WiFi.h>
#include <string.h>
#include "saleBellWiFiSettings.h"
#include "saleBellNetwork.h"
#include "saleBellCloud.h"

// Existing main-sketch drawing helpers.
void drawHeader(const String& title);
void drawFittedText(String value, int x, int y, int textSize, int maxWidth);

namespace {
constexpr int MAX_NETWORKS = 30;
constexpr int PAGE_SIZE = 5;
constexpr int ROW_TOP = 218;
constexpr int ROW_STEP = 64;
constexpr int ROW_HEIGHT = 56;
constexpr int KEY_TOP = 240;
constexpr int KEY_STEP = 62;
constexpr int ACTION_TOP = 505;
constexpr int ACTION_HEIGHT = 64;

struct Network {
    String ssid;
    int32_t rssi;
    bool open;
};

Network networks[MAX_NETWORKS];
int networkCount = 0;
int page = 0;
bool scanning = false;
enum class View { List, SSID, Password };
View view = View::List;
enum class Keys { Lower, Upper, Symbols };
Keys keys = Keys::Lower;
String selectedSSID;
String draft;
String notice;

const char* const LOWER[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm-_"};
const char* const UPPER[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM-_"};
const char* const SYMBOLS[] = {"!@#$%^&*()", "~`-_=+[]{}", "\\|;:'\",.<>?", "/"};

int w() { return M5.Display.width(); }
uint16_t mauve() { return M5.Display.color565(128,86,106); }
uint16_t blush() { return M5.Display.color565(241,214,223); }
uint16_t sage() { return M5.Display.color565(213,230,212); }
uint16_t paper() { return M5.Display.color565(255,255,255); }

bool inside(int x, int y, int left, int top, int width, int height) {
    return x >= left && x < left + width && y >= top && y < top + height;
}

void text(const String& value, int x, int y, int size, int limit) {
    M5.Display.setTextColor(mauve());
    drawFittedText(value, x, y, size, limit);
}

void button(const String& label, int x, int y, int width, int height,
            uint16_t color, int size = 3) {
    M5.Display.fillRoundRect(x, y, width, height, 12, color);
    text(label, x + width / 2, y + (height - size * 8) / 2, size, width - 12);
}

const char* const* keyRows() {
    if (keys == Keys::Upper) return UPPER;
    if (keys == Keys::Symbols) return SYMBOLS;
    return LOWER;
}

void clearEntry() {
    selectedSSID = "";
    draft = "";
    keys = Keys::Lower;
}

void finishScan(int16_t count) {
    scanning = false;
    networkCount = 0;
    page = 0;

    if (count < 0) {
        notice = "Scan failed - try again or enter network manually";
        WiFi.scanDelete();
        return;
    }

    // Keep one entry for each SSID, preferring the strongest signal.
    for (int i = 0; i < count && i < 255; i++) {
        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0 || ssid.length() > 32) continue;
        int32_t rssi = WiFi.RSSI(i);
        bool isOpen = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;

        int existing = -1;
        for (int j = 0; j < networkCount; j++) {
            if (networks[j].ssid == ssid) {
                existing = j;
                break;
            }
        }
        if (existing >= 0) {
            if (rssi > networks[existing].rssi) networks[existing] = {ssid, rssi, isOpen};
            continue;
        }

        if (networkCount < MAX_NETWORKS) {
            networks[networkCount++] = {ssid, rssi, isOpen};
        } else {
            // Replace the weakest entry if the incoming one is stronger.
            int weakest = 0;
            for (int j = 1; j < networkCount; j++)
                if (networks[j].rssi < networks[weakest].rssi) weakest = j;
            if (rssi > networks[weakest].rssi) networks[weakest] = {ssid, rssi, isOpen};
        }
    }

    for (int i = 0; i < networkCount; i++) {
        for (int j = i + 1; j < networkCount; j++) {
            if (networks[j].rssi > networks[i].rssi) {
                Network temp = networks[i];
                networks[i] = networks[j];
                networks[j] = temp;
            }
        }
    }
    WiFi.scanDelete();
    notice = networkCount ? "Choose a network or enter one manually" : "No networks found";
}

void startScan() {
    if (scanning || wifiChangeInProgress()) return;
    WiFi.scanDelete();
    notice = "Scanning for nearby networks...";
    networkCount = 0;
    page = 0;
    int16_t result = WiFi.scanNetworks(true, false);
    if (result == WIFI_SCAN_RUNNING) scanning = true;
    else finishScan(result);
}

void drawList() {
    drawHeader("Wi-Fi Settings");
    const int width = w();
    String connection = WiFi.status() == WL_CONNECTED
        ? String("Connected: ") + WiFi.SSID()
        : getWiFiStatus();

    text(connection, width / 2, 143, 3, width - 60);
    text(wifiChangeInProgress() ? getWiFiChangeResult() :
         notice.length() ? notice :
         getWiFiChangeResult().length() ? getWiFiChangeResult() :
         String("Choose a network to connect"),
         width / 2, 180, 2, width - 60);

    if (!scanning && !wifiChangeInProgress()) {
        for (int r = 0; r < PAGE_SIZE; r++) {
            int i = page * PAGE_SIZE + r;
            if (i >= networkCount) break;
            const Network& network = networks[i];
            int y = ROW_TOP + r * ROW_STEP;
            bool connected = WiFi.status() == WL_CONNECTED && WiFi.SSID() == network.ssid;
            M5.Display.fillRoundRect(30, y, width - 60, ROW_HEIGHT, 12,
                                     connected ? sage() : paper());
            text(network.ssid, width * 3 / 8, y + 15, 3, width * 3 / 4 - 80);
            String info = connected ? String("Connected") :
                String(network.open ? "Open" : "Secured") + " | " + String(network.rssi) + " dBm";
            text(info, width * 7 / 8, y + 21, 2, width / 4 - 40);
        }
    }

    const int bw = (width - 60) / 5;
    const char* labels[] = {"Back", "Previous", "Next", "Enter manually", "Scan networks"};
    for (int i = 0; i < 5; i++)
        button(labels[i], 30 + i * bw + 3, 552, bw - 6, 52,
               i == 4 ? sage() : blush(), 2);
    int pages = networkCount ? (networkCount + PAGE_SIZE - 1) / PAGE_SIZE : 1;
    text(String(page + 1) + " / " + String(pages), width / 2, 613, 2, width - 60);
}

void drawKeyboard() {
    const int width = w();
    bool password = view == View::Password;
    drawHeader(password ? "Wi-Fi Password" : "Enter Wi-Fi Network");
    text(password ? String("Network: ") + selectedSSID : String("Enter the exact network name"),
         width / 2, 143, 3, width - 60);
    String displayed;
    if (password) {
        for (unsigned int i = 0; i < draft.length(); i++) displayed += '*';
    } else displayed = draft;
    if (displayed.length() == 0) displayed = password ? "Enter password (leave empty for open network)" : "Network name";
    M5.Display.fillRoundRect(30, 179, width - 60, 55, 12, paper());
    text(displayed, width / 2, 195, 3, width - 90);

    const char* const* rows = keyRows();
    const int kw = (width - 60) / 12;
    for (int r = 0; r < 4; r++) {
        const int len = strlen(rows[r]);
        const int left = (width - len * kw) / 2;
        for (int c = 0; c < len; c++) {
            String key;
            key += rows[r][c];
            button(key, left + c * kw + 3, KEY_TOP + r * KEY_STEP,
                   kw - 6, KEY_STEP - 6, paper());
        }
    }

    const int bw = (width - 60) / 6;
    const char* labels[] = {"Cancel", "Shift", "Symbols", "Space", "Delete",
                            password ? "Connect" : "Next"};
    for (int i = 0; i < 6; i++)
        button(labels[i], 30 + i * bw + 3, ACTION_TOP, bw - 6, ACTION_HEIGHT,
               i == 5 ? sage() : blush(), 2);
    text(notice.length() ? notice :
         password ? "Password is hidden; credentials saved only after connection" :
                    "Network names are case-sensitive",
         width / 2, 605, 2, width - 60);
}

bool keyboardTap(int x, int y) {
    const int width = w();
    const char* const* rows = keyRows();
    const int kw = (width - 60) / 12;
    unsigned int limit = view == View::SSID ? 32 : 63;
    notice = "";

    for (int r = 0; r < 4; r++) {
        int len = strlen(rows[r]);
        int left = (width - len * kw) / 2;
        for (int c = 0; c < len; c++) {
            if (inside(x,y,left+c*kw+3,KEY_TOP+r*KEY_STEP,kw-6,KEY_STEP-6)) {
                if (draft.length() < limit) draft += rows[r][c];
                return true;
            }
        }
    }

    const int bw = (width - 60) / 6;
    for (int i = 0; i < 6; i++) {
        if (!inside(x,y,30+i*bw+3,ACTION_TOP,bw-6,ACTION_HEIGHT)) continue;
        if (i == 0) {
            clearEntry();
            view = View::List;
        } else if (i == 1) {
            keys = keys == Keys::Upper ? Keys::Lower : Keys::Upper;
        } else if (i == 2) {
            keys = keys == Keys::Symbols ? Keys::Lower : Keys::Symbols;
        } else if (i == 3) {
            if (draft.length() < limit) draft += ' ';
        } else if (i == 4) {
            if (draft.length()) draft.remove(draft.length() - 1);
        } else if (view == View::SSID) {
            if (!draft.length()) {
                notice = "Enter a network name first";
                return true;
            }
            selectedSSID = draft;
            draft = "";
            keys = Keys::Lower;
            view = View::Password;
        } else {
            if (scanning || wifiChangeInProgress()) {
                notice = "Wait for the current network operation to finish";
                return true;
            }
            if (!startWiFiChange(selectedSSID, draft)) {
                notice = getWiFiChangeResult();
                return true;
            }
            resetCloudConnection();
            clearEntry();
            view = View::List;
        }
        return true;
    }
    return false;
}
} // namespace

void openWiFiSettings() {
    clearEntry();
    view = View::List;
    notice = "";
}

void closeWiFiSettings() {
    clearEntry();
    view = View::List;
    notice = "";
}

void drawWiFiSettings() {
    if (view == View::List) drawList();
    else drawKeyboard();
}

bool handleWiFiSettingsTap(int x, int y) {
    if (view != View::List) return keyboardTap(x,y);
    const int width = w();
    const int bw = (width - 60) / 5;

    for (int i = 1; i < 5; i++) {
        if (!inside(x,y,30+i*bw+3,552,bw-6,52)) continue;
        if (wifiChangeInProgress()) return false;
        if (i == 1 && page > 0) page--;
        else if (i == 2 && (page + 1) * PAGE_SIZE < networkCount) page++;
        else if (i == 3 && !scanning) {
            clearEntry();
            notice = "";
            view = View::SSID;
        } else if (i == 4) startScan();
        return true;
    }

    if (scanning || wifiChangeInProgress()) return false;
    for (int r = 0; r < PAGE_SIZE; r++) {
        int i = page * PAGE_SIZE + r;
        if (i < networkCount && inside(x,y,30,ROW_TOP+r*ROW_STEP,width-60,ROW_HEIGHT)) {
            clearEntry();
            selectedSSID = networks[i].ssid;
            notice = networks[i].open ? "Open network - leave password empty" : "";
            view = View::Password;
            return true;
        }
    }
    return false;
}

// Return true when the list-level Back button was tapped (not keyboard Cancel).
bool wifiSettingsBackTapped(int x, int y) {
    const int bw = (w() - 60) / 5;
    return view == View::List && inside(x,y,33,552,bw-6,52);
}

bool updateWiFiSettings() {
    if (!scanning) return false;
    int16_t result = WiFi.scanComplete();
    if (result == WIFI_SCAN_RUNNING) return false;
    finishScan(result);
    return true;
}
