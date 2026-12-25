#include <M5Unified.h>
#include <time.h>
#include "sounds.h"
#include "saleBellNetwork.h"
#include "saleBellCloud.h"
#include "marketplaceEvent.h"
#include "saleBellStorage.h"
#include "saleBellMode.h"
#include "saleBellReports.h"
#include "saleBellNavigation.h"
#include "saleBellSettings.h"
#include "saleBellCloset.h"
#include "saleBellWiFiSettings.h"
#include "saleBellUI.h"

// SALEBELL_GMAIL_SETUP_V2
#if __has_include("saleBellSetupLink.h")
#include "saleBellSetupLink.h"
#else
#define SALEBELL_RESALE_SETUP_URL ""
#define SALEBELL_EBAY_SETUP_URL ""
#endif

int64_t salesTotalCents = 0;
int offerCount = 0, messageCount = 0, eventCount = 0;
bool isRestoringHistory = false;
String latestActivity = "No activity yet";
String latestDetails = "Waiting for an event";

// Keep a bounded inbox of the newest persisted or preview events.
constexpr int MAX_RECENT_EVENTS = 30;
MarketplaceEvent recentEvents[MAX_RECENT_EVENTS];
int recentEventCount = 0;

int screenWidth, screenHeight;
constexpr int MARGIN = 30;
constexpr int NAV_HEIGHT = 80;
constexpr int HOME_ACTION_Y = 587;
constexpr int HOME_ACTION_HEIGHT = 43;
constexpr int INBOX_PAGE_SIZE = 4;
int inboxFilter = 0, inboxPage = 0;
bool reportMonth = false;
bool modeChangeArmed = false, wifiSettingsOpen = false;
bool accountSetupOpen = false;
bool setupEbaySelected = false;
bool saleAlertVisible = false;
unsigned long saleAlertStarted = 0;
MarketplaceEvent saleAlertEvent;
constexpr unsigned long SALE_ALERT_MS = 6500;

// Read power at a fixed interval instead of on every screen redraw.
constexpr unsigned long BATTERY_REFRESH_MS = 5000;
constexpr int LOW_BATTERY_PERCENT = 20;
constexpr int BATTERY_SAMPLE_COUNT = 3;

enum class BatteryState {
    Unavailable,
    Checking,
    Charging,
    Estimated
};

BatteryState batteryState = BatteryState::Unavailable;

int batteryPercent = -1;
int batterySamples[BATTERY_SAMPLE_COUNT] = {};
int batterySampleCount = 0;
int batterySampleIndex = 0;

unsigned long lastBatteryRead = 0;

using UI::Text;
using UI::Align;
using UI::Icon;

String formatMoney(int64_t cents) {
    return "$" + String(cents / 100.0, 2);
}
String platformLabel(const String& platform) {
    if (platform == "poshmark") return "Poshmark";
    if (platform == "depop") return "Depop";
    if (platform == "vinted") return "Vinted";
    if (platform == "ebay") return "eBay";
    return platform;
}

String clockLabel(const char* pattern) {
    time_t now = time(nullptr);
    struct tm localTime = {};
    char buffer[40] = {};
    if (now < 1735689600 || !localtime_r(&now, &localTime) ||
        !strftime(buffer, sizeof(buffer), pattern, &localTime)) return "";
    return String(buffer);
}

// Existing Closet and Wi-Fi screens share these two drawing helpers.
void drawFittedText(String value, int x, int y, int textSize, int maxWidth) {
    UI::legacyCenter(value, x, y, textSize, maxWidth);
}
// Discard readings from a previous power state.
void resetBatterySamples() {
    batterySampleCount = 0;
    batterySampleIndex = 0;
}

// The middle of three readings rejects a single high or low outlier.
int medianBatteryLevel() {
    int a = batterySamples[0];
    int b = batterySamples[1];
    int c = batterySamples[2];

    if (a > b) {
        int temp = a;
        a = b;
        b = temp;
    }

    if (b > c) {
        int temp = b;
        b = c;
        c = temp;
    }

    if (a > b) {
        int temp = a;
        a = b;
        b = temp;
    }

    return b;
}

bool refreshBatteryStatus(bool force) {
    unsigned long now = millis();

    if (!force && now - lastBatteryRead < BATTERY_REFRESH_MS) {
        return false;
    }

    lastBatteryRead = now;

    int level = M5.Power.getBatteryLevel();
    int voltage = M5.Power.getBatteryVoltage();

    // Compatible with M5Unified's bool and older charging-state enum.
    bool charging = static_cast<int>(M5.Power.isCharging()) == 1;

    BatteryState nextState = BatteryState::Unavailable;
    int nextPercent = -1;

    if (level < 0 || level > 100 || voltage <= 0) {

        // An invalid measurement is not an empty battery.
        resetBatterySamples();

    } else if (charging) {

        // Charging voltage can inflate the battery estimate.
        resetBatterySamples();
        nextState = BatteryState::Charging;

    } else {

        batterySamples[batterySampleIndex] = level;

        batterySampleIndex =
            (batterySampleIndex + 1) % BATTERY_SAMPLE_COUNT;

        if (batterySampleCount < BATTERY_SAMPLE_COUNT) {
            ++batterySampleCount;
        }

        nextState = BatteryState::Checking;

        if (level <= LOW_BATTERY_PERCENT) {

            // Do not delay a valid low-battery warning.
            nextPercent = level;
            nextState = BatteryState::Estimated;

        } else if (batterySampleCount == BATTERY_SAMPLE_COUNT) {

            nextPercent = medianBatteryLevel();
            nextState = BatteryState::Estimated;

        } else if (
            batteryState == BatteryState::Estimated &&
            batteryPercent <= LOW_BATTERY_PERCENT
        ) {

            // Preserve an early low-battery warning.
            nextPercent = batteryPercent;
            nextState = BatteryState::Estimated;
        }
    }

    bool changed =
        nextPercent != batteryPercent ||
        nextState != batteryState;

    batteryPercent = nextPercent;
    batteryState = nextState;

    if (force || changed) {
        Serial.printf(
            "Battery: raw=%d%%, voltage=%dmV, charging=%s, estimate=%d (state=%d)\n",
            level,
            voltage,
            charging ? "yes" : "no",
            batteryPercent,
            static_cast<int>(batteryState)
        );
    }

    return changed;
}

void drawBatteryStatus() {
    const int x = screenWidth - 200;
    const int y = 10;

    const bool known =
        batteryState == BatteryState::Estimated;

    const bool charging =
        batteryState == BatteryState::Charging;

    const bool low =
        known && batteryPercent <= LOW_BATTERY_PERCENT;

    uint16_t color = low
        ? M5.Display.color565(164, 61, 60)
        : (known || charging)
            ? UI::darkSage()
            : UI::muted();

    // Draw the battery outline.
    M5.Display.drawRoundRect(x, y, 38, 20, 4, color);
    M5.Display.fillRoundRect(x + 39, y + 6, 4, 8, 1, color);

    if (known) {

        int filled = 32 * batteryPercent / 100;

        if (filled > 0) {
            M5.Display.fillRect(
                x + 3,
                y + 3,
                filled,
                14,
                color
            );
        }

    } else if (charging) {

        // Draw a lightning bolt instead of a charge percentage.
        M5.Display.drawLine(
            x + 21, y + 3,
            x + 14, y + 11,
            color
        );

        M5.Display.drawLine(
            x + 14, y + 11,
            x + 23, y + 11,
            color
        );

        M5.Display.drawLine(
            x + 23, y + 11,
            x + 17, y + 17,
            color
        );
    }

    String label = "--";

    if (charging) {

        label = "Charging";

    } else if (known) {

        label = String("~") + String(batteryPercent) + "%";

        if (low) {
            label += " Low";
        }

    } else if (batteryState == BatteryState::Checking) {

        label = "Checking...";
    }

    UI::text(
        label,
        x + 51,
        10,
        Text::Small,
        color,
        132
    );
}

void drawWiFiStatus() {
    const String& status = getWiFiStatus();
    bool connected = status == "Wi-Fi connected";
    int left = screenWidth * 2 / 3;
    int batteryLeft = screenWidth - 200;
    M5.Display.fillRect(left,0,screenWidth-left,42,UI::cream());
    UI::icon(Icon::Wifi,left+22,20,26,connected?UI::darkSage():UI::muted());
    UI::text(status,left+43,10,Text::Small,
             connected?UI::darkSage():UI::mauve(),batteryLeft-left-53);
    drawBatteryStatus();
}
void drawHeaderClock() {
    String date = clockLabel("%a, %b %d   %I:%M %p");
    M5.Display.fillRect(0,0,screenWidth/3,42,UI::cream());
    UI::text(date.length()?date:String("Waiting for clock"),MARGIN,10,
             Text::Small,UI::muted(),screenWidth/3-40);
}
void drawHeader(const String& title) {
    M5.Display.fillScreen(UI::cream());
    drawHeaderClock();
    String mode = isDemoMode() ? "DEMO MODE" : "LIVE MODE";
    UI::text(mode,screenWidth/2,10,Text::Small,UI::muted(),screenWidth/3-20,Align::Center);
    drawWiFiStatus();
    UI::text(title,screenWidth/2,52,Text::Title,UI::ink(),screenWidth-100,Align::Center);
    M5.Display.drawLine(MARGIN,119,screenWidth-MARGIN,119,UI::line());
}

static String eventTypeLabel(const MarketplaceEvent& event) {
    return event.type=="sale"?"Sale":event.type=="offer"?"Offer":"Message";
}
static uint16_t platformBackground(const String& platform) {
    if(platform=="poshmark")return UI::paleBlush();
    if(platform=="depop")return UI::gold();
    if(platform=="vinted")return UI::sage();
    return UI::paper();
}
static uint16_t platformText(const String& platform) {
    if(platform=="vinted")return UI::darkSage();
    if(platform=="depop")return UI::darkGold();
    return UI::mauve();
}
static void platformBadge(const String& platform,int x,int y,int width,int h) {
    UI::card(x,y,width,h,platformBackground(platform),true);
    UI::text(platformLabel(platform),x+width/2,y+(h-24)/2,
             Text::Label,platformText(platform),width-18,Align::Center);
}
static void drawEventRow(const MarketplaceEvent& event,int y,int h) {
    int w=screenWidth-2*MARGIN;
    UI::card(MARGIN,y,w,h,UI::paper(),true);
    platformBadge(event.platform,MARGIN+16,y+(h-48)/2,180,48);
    const int detailX=MARGIN+222;
    UI::text(eventTypeLabel(event),detailX,y+9,Text::Label,UI::ink(),w-490);
    String item=event.itemName.length()?event.itemName:String("Marketplace message");
    UI::text(item,detailX,y+40,Text::Body,UI::muted(),w-490);
    if(event.type!="message") {
        UI::text(formatMoney(event.amountCents),screenWidth-MARGIN-22,y+8,Text::Label,
                 event.type=="sale"?UI::darkSage():UI::darkGold(),225,Align::Right);
    }
    UI::text(formatEventLocalTime(event.timestamp),screenWidth-MARGIN-22,y+40,Text::Small,
             UI::muted(),225,Align::Right);
}
static void metricCard(int x,int y,int w,int h,UI::Icon icon,const String& label,const String& value,
                       uint16_t bg,uint16_t accent) {
    UI::card(x,y,w,h,bg);
    UI::icon(icon,x+w/2,y+39,39,accent);
    UI::text(value,x+w/2,y+73,Text::Big,UI::ink(),w-24,Align::Center);
    UI::text(label,x+w/2,y+h-37,Text::Label,accent,w-22,Align::Center);
}

void drawDashboard() {
    drawHeader("The Sale Bell");
    SalesReport report = getSalesReport();
    int gap=16, w=(screenWidth-2*MARGIN-3*gap)/4;
    metricCard(MARGIN,140,w,178,Icon::Coin,"This week",
               report.clockReady?formatMoney(report.weekCents):String("--"),UI::sage(),UI::darkSage());
    metricCard(MARGIN+w+gap,140,w,178,Icon::Tag,"Sold this week",
               report.clockReady?String(report.weekSaleCount):String("--"),UI::paleBlush(),UI::mauve());
    metricCard(MARGIN+2*(w+gap),140,w,178,Icon::Offer,"Offers received",
               String(offerCount),UI::gold(),UI::darkGold());
    metricCard(MARGIN+3*(w+gap),140,w,178,Icon::Message,"Messages received",
               String(messageCount),UI::sage(),UI::darkSage());

    UI::text("Recent activity",MARGIN,340,Text::Title,UI::ink(),screenWidth/2);
    UI::text("View inbox >",screenWidth-MARGIN,346,Text::Label,UI::mauve(),240,Align::Right);
    if(!recentEventCount){
        UI::card(MARGIN,390,screenWidth-2*MARGIN,175,UI::paper(),true);
        UI::icon(Icon::Inbox,screenWidth/2,435,44,UI::mauve());
        UI::text("You're all caught up",screenWidth/2,475,Text::Label,UI::ink(),
                 screenWidth-80,Align::Center);
        UI::text("New marketplace activity will appear here.",screenWidth/2,510,Text::Small,
                 UI::muted(),screenWidth-80,Align::Center);
    }else{
        drawEventRow(recentEvents[0],390,82);
        if(recentEventCount>1)drawEventRow(recentEvents[1],484,82);
    }
    int buttonW=(screenWidth-2*MARGIN-20)/2;
    UI::button(isDemoMode()?"Simulate event":"Open inbox",MARGIN,HOME_ACTION_Y,buttonW,HOME_ACTION_HEIGHT);
    String sound=getSettings().muted?"Sound: off":getSettings().volumePercent==0?"Volume: 0%":"Sound: on";
    UI::button(sound,MARGIN+buttonW+20,HOME_ACTION_Y,buttonW,HOME_ACTION_HEIGHT);
}

static bool matchesFilter(const MarketplaceEvent& event){
    return inboxFilter==0 || (inboxFilter==1&&event.type=="sale") ||
           (inboxFilter==2&&event.type=="offer") || (inboxFilter==3&&event.type=="message");
}
static int filteredCount(){
    int count=0;
    for(int i=0;i<recentEventCount;i++)if(matchesFilter(recentEvents[i]))count++;
    return count;
}
static int pagesForInbox(){
    int count=filteredCount();return count?(count+INBOX_PAGE_SIZE-1)/INBOX_PAGE_SIZE:1;
}
void drawActivityScreen(){
    drawHeader("Inbox");
    const char* labels[]={"All","Sales","Offers","Messages"};
    int counts[4]={recentEventCount,0,0,0};
    for(int i=0;i<recentEventCount;i++){
        if(recentEvents[i].type=="sale")counts[1]++;
        else if(recentEvents[i].type=="offer")counts[2]++;
        else if(recentEvents[i].type=="message")counts[3]++;
    }
    int bw=(screenWidth-2*MARGIN-3*12)/4;
    for(int i=0;i<4;i++)
        UI::button(String(labels[i])+" ("+String(counts[i])+")",MARGIN+i*(bw+12),135,bw,48,inboxFilter==i);
    int pages=pagesForInbox();
    if(inboxPage>=pages)inboxPage=pages-1;
    int seen=0,shown=0;
    for(int i=0;i<recentEventCount&&shown<INBOX_PAGE_SIZE;i++){
        if(!matchesFilter(recentEvents[i]))continue;
        if(seen++<inboxPage*INBOX_PAGE_SIZE)continue;
        drawEventRow(recentEvents[i],199+shown*87,78);
        shown++;
    }
    if(!shown)UI::text("No matching recent activity",screenWidth/2,332,
                       Text::Title,UI::muted(),screenWidth-80,Align::Center);
    UI::button("Previous",MARGIN,572,190,50);
    UI::button("Next",screenWidth-MARGIN-190,572,190,50);
    UI::text(String(inboxPage+1)+" / "+String(pages)+"  |  Latest 30 events",
             screenWidth/2,589,Text::Small,UI::muted(),screenWidth-480,Align::Center);
}
bool handleInboxTap(int x,int y){
    int bw=(screenWidth-2*MARGIN-3*12)/4;
    for(int i=0;i<4;i++)
        if(UI::hit(x,y,MARGIN+i*(bw+12),135,bw,48)){
            inboxFilter=i;inboxPage=0;return true;
        }
    if(UI::hit(x,y,MARGIN,572,190,50)){if(inboxPage>0)inboxPage--;return true;}
    if(UI::hit(x,y,screenWidth-MARGIN-190,572,190,50)){
        if(inboxPage+1<pagesForInbox())inboxPage++;
        return true;
    }
    return false;
}

static void miniStat(int x,int y,int w,int h,const String& title,const String& value,
                     uint16_t bg){
    UI::card(x,y,w,h,bg);
    UI::text(title,x+18,y+13,Text::Small,UI::muted(),w-36);
    UI::text(value,x+18,y+44,Text::Big,UI::ink(),w-36);
}
static void drawSalesChart(const SalesReport& report,int x,int y,int w,int h){
    UI::card(x,y,w,h,UI::paper(),true);
    UI::text(reportMonth?"Daily sales this month":"Daily sales this week",
             x+18,y+13,Text::Label,UI::ink(),w-36);
    if(!report.clockReady){
        UI::text("Waiting for clock sync",x+w/2,y+h/2,Text::Body,UI::muted(),w-36,Align::Center);
        return;
    }
    int n=reportMonth?report.monthDays:7;
    if(n<=0)return;
    const int64_t* values=reportMonth?report.monthDailyCents:report.weekDailyCents;
    int64_t peak=0;
    for(int i=0;i<n;i++)if(values[i]>peak)peak=values[i];
    int baseline=y+h-50, top=y+82, left=x+108, right=x+w-20;
    UI::text("$0",left-10,baseline-6,Text::Small,UI::muted(),50,Align::Right);
    if(peak>0)UI::text(formatMoney(peak),left-8,top-15,Text::Small,UI::muted(),96,Align::Right);
    for(int r=0;r<=3;r++){
        int yy=top+(baseline-top)*r/3;
        M5.Display.drawLine(left,yy,right,yy,UI::line());
    }
    const char* weekdays[]={"Mon","Tue","Wed","Thu","Fri","Sat","Sun"};
    int slot=(right-left)/n;
    int bw=slot*2/3;
    if(bw<4)bw=4;
    for(int i=0;i<n;i++){
        int barH=peak>0?static_cast<int>(static_cast<double>(values[i])*(baseline-top)/peak):0;
        int cx=left+i*slot+slot/2;
        if(barH>0)M5.Display.fillRoundRect(cx-bw/2,baseline-barH,bw,barH,3,UI::darkSage());
        if(!reportMonth || i==0 || i==7 || i==14 || i==21 || i==n-1)
            UI::text(reportMonth?String(i+1):String(weekdays[i]),cx,baseline+11,Text::Small,
                     UI::muted(),reportMonth?48:slot,Align::Center);
    }
    if(peak==0)UI::text("No sales recorded",x+w/2,y+h/2,Text::Body,UI::muted(),w-40,Align::Center);
}
void drawReportsScreen(){
    drawHeader("Sales Reports");
    UI::button("Week",MARGIN,132,140,48,!reportMonth);
    UI::button("Month",MARGIN+152,132,140,48,reportMonth);
    UI::button("Personal bests >",screenWidth-MARGIN-240,132,240,48);
    SalesReport report=getSalesReport();
    int64_t total=reportMonth?report.monthCents:report.weekCents;
    unsigned int count=reportMonth?report.monthSaleCount:report.weekSaleCount;
    int detailW=400, gap=18, leftW=screenWidth-2*MARGIN-detailW-gap;
    int statGap=12, mainW=leftW*45/100, smallW=(leftW-mainW-2*statGap)/2;
    miniStat(MARGIN,196,mainW,126,reportMonth?"Monthly gross sales":"Weekly gross sales",
             report.clockReady?formatMoney(total):String("--"),UI::sage());
    miniStat(MARGIN+mainW+statGap,196,smallW,126,"Sold",
             report.clockReady?String(count):String("--"),UI::paleBlush());
    miniStat(MARGIN+mainW+smallW+2*statGap,196,smallW,126,"Avg. sale",
             report.clockReady?formatMoney(count?(total+count/2)/count:0):String("--"),UI::gold());
    drawSalesChart(report,MARGIN,338,leftW,278);
    int dx=MARGIN+leftW+gap;
    UI::card(dx,196,detailW,420,UI::paper(),true);
    UI::text("By marketplace",dx+20,214,Text::Title,UI::ink(),detailW-40);
    const char* names[]={"poshmark","depop","vinted","ebay"};
    const int64_t* platform=reportMonth?report.monthByPlatform:report.weekByPlatform;
    for(int i=0;i<4;i++){
        int yy=273+i*70;
        platformBadge(names[i],dx+18,yy,174,46);
        UI::text(report.clockReady?formatMoney(platform[i]):String("--"),dx+detailW-22,yy+11,
                 Text::Label,UI::ink(),detailW-218,Align::Right);
        M5.Display.drawLine(dx+20,yy+59,dx+detailW-20,yy+59,UI::line());
    }
    UI::text("Today",dx+20,563,Text::Label,UI::muted(),120);
    UI::text(report.clockReady?formatMoney(report.todayCents):String("--"),dx+detailW-22,560,
             Text::Title,UI::darkSage(),detailW-170,Align::Right);
}
bool handleReportsTap(int x,int y){
    if(UI::hit(x,y,MARGIN,132,140,48)){reportMonth=false;return true;}
    if(UI::hit(x,y,MARGIN+152,132,140,48)){reportMonth=true;return true;}
    if(UI::hit(x,y,screenWidth-MARGIN-240,132,240,48)){
        setCurrentScreen(SaleBellScreen::Records);return true;}
    return false;
}

void drawRecordsScreen(){
    drawHeader("Personal Bests");
    UI::button("< Reports",MARGIN,132,175,46);
    SalesReport r=getSalesReport();
    int w=(screenWidth-2*MARGIN-32)/3;
    metricCard(MARGIN,195,w,168,Icon::Tag,"Biggest sale",formatMoney(r.bestSaleCents),UI::paleBlush(),UI::mauve());
    metricCard(MARGIN+w+16,195,w,168,Icon::Coin,"Best day",formatMoney(r.bestDayCents),UI::paleBlush(),UI::mauve());
    metricCard(MARGIN+2*(w+16),195,w,168,Icon::Chart,"Best week",formatMoney(r.bestWeekCents),UI::paleBlush(),UI::mauve());
    metricCard(MARGIN,381,w,168,Icon::Trophy,"Best month",formatMoney(r.bestMonthCents),UI::gold(),UI::darkGold());
    metricCard(MARGIN+w+16,381,w,168,Icon::Check,"Current streak",
               r.clockReady?String(r.currentStreak)+" days":String("--"),UI::sage(),UI::darkSage());
    metricCard(MARGIN+2*(w+16),381,w,168,Icon::Coin,"Lifetime sales",formatMoney(r.lifetimeCents),UI::sage(),UI::darkSage());
    UI::text(String(r.saleCount)+" total items sold",screenWidth/2,584,Text::Body,UI::muted(),
             screenWidth-80,Align::Center);
}

constexpr int SETTING_Y=135, SETTING_STEP=97, SETTING_H=86;
static int rowY(int row){return SETTING_Y+row*SETTING_STEP;}
static void settingRow(int row,UI::Icon icon,const String& title,const String& subtitle){
    int y=rowY(row);
    UI::card(MARGIN,y,screenWidth-2*MARGIN,SETTING_H,UI::paper(),true);
    UI::icon(icon,MARGIN+41,y+SETTING_H/2,37,UI::mauve());
    UI::text(title,MARGIN+82,y+10,Text::Label,UI::ink(),screenWidth/2-120);
    if(subtitle.length())UI::text(subtitle,MARGIN+82,y+44,Text::Small,UI::muted(),screenWidth/2-120);
}
void applySoundSettings(){
    int percent=getSettings().volumePercent;
    M5.Speaker.setVolume(static_cast<uint8_t>((percent*255+50)/100));
    if(!notificationsAudible())M5.Speaker.stop();
}
void drawAccountSetupScreen(){
    drawHeader("Connect Gmail");
    UI::button("< Settings",MARGIN,64,230,47);
    const int tabW=(screenWidth-2*MARGIN-16)/2;
    UI::button("Poshmark / Depop / Vinted",MARGIN,133,tabW,48,!setupEbaySelected);
    UI::button("eBay",MARGIN+tabW+16,133,tabW,48,setupEbaySelected);
    UI::card(MARGIN,191,screenWidth-2*MARGIN,426,UI::paper(),true);
    const String link = setupEbaySelected ? SALEBELL_EBAY_SETUP_URL : SALEBELL_RESALE_SETUP_URL;
    if (!link.startsWith("https://script.google.com/macros/s/") ||
        !link.endsWith("/exec") || link.length()>160) {
        UI::text("Setup link not configured",screenWidth/2,250,Text::Title,UI::ink(),
                 screenWidth-100,Align::Center);
        UI::text("Ask the device owner to finish setup.",screenWidth/2,325,Text::Body,UI::muted(),
                 screenWidth-100,Align::Center);
        return;
    }
    const int qrSize=294, qrX=screenWidth/4-qrSize/2, qrY=240;
    M5.Display.fillRect(qrX-30,qrY-30,qrSize+60,qrSize+60,UI::white());
    M5.Display.qrcode(link.c_str(),qrX,qrY,qrSize,8);
    UI::text("Scan with your phone camera",screenWidth/4,568,Text::Label,
             UI::mauve(),screenWidth/2-80,Align::Center);
    const int x=screenWidth/2+40, width=screenWidth/2-90;
    UI::text(setupEbaySelected?"Connect eBay Gmail":"Connect resale Gmail",x,225,Text::Title,UI::ink(),width);
    UI::text("1. Scan and sign in to the matching Gmail",x,300,Text::Body,UI::ink(),width);
    UI::text("2. Preview your history",x,351,Text::Body,UI::ink(),width);
    UI::text("3. Set Data mode to LIVE",x,402,Text::Body,UI::ink(),width);
    UI::text("4. Approve on your phone",x,453,Text::Body,UI::ink(),width);
    UI::text("Repeat for your other Gmail account.",x,540,Text::Small,UI::muted(),width);
}

void drawSettingsScreen(){
    drawHeader("Settings");
    UI::button("Connect Gmail >",MARGIN,64,230,47,true);
    const auto& settings=getSettings();
    int right=screenWidth-MARGIN-20, control=right-330;
    settingRow(0,Icon::Volume,"Volume","Notification volume");
    UI::button("-",control,rowY(0)+15,68,55);
    UI::button("+",right-68,rowY(0)+15,68,55);
    int trackX=control+88, trackW=154;
    M5.Display.fillRoundRect(trackX,rowY(0)+34,trackW,8,4,UI::line());
    int fill=trackW*settings.volumePercent/100;
    if(fill>0)M5.Display.fillRoundRect(trackX,rowY(0)+34,fill,8,4,UI::mauve());
    UI::text(String(settings.volumePercent)+"%",trackX+trackW/2,rowY(0)+47,Text::Small,UI::muted(),trackW,Align::Center);
    settingRow(1,Icon::Wifi,"Wi-Fi",getWiFiStatus());
    UI::button("Configure >",control,rowY(1)+15,330,55);
    settingRow(2,Icon::Moon,"Work Mode","Silence alerts while sales are tracked");
    UI::button(settings.workMode?"Exit Work Mode":"Enable Work Mode",control,rowY(2)+15,330,55,true);
    settingRow(3,Icon::Bell,"Notification sound",settings.muted?"Notifications are muted":"Sale, offer and message sounds");
    UI::button(settings.muted?"OFF":"ON",control,rowY(3)+15,330,55,!settings.muted);
    settingRow(4,Icon::Settings,"Data mode","Tap twice to change mode and restart");
    String label=modeChangeArmed?(settings.demoMode?"Confirm LIVE":"Confirm DEMO"):(settings.demoMode?"DEMO":"LIVE");
    UI::button(label,control,rowY(4)+15,330,55,modeChangeArmed);
}

bool handleSettingsTap(int x,int y){
    if(UI::hit(x,y,MARGIN,64,230,47)){
        accountSetupOpen=true;setupEbaySelected=false;modeChangeArmed=false;return true;
    }
    int right=screenWidth-MARGIN-20, control=right-330;
    if(UI::hit(x,y,control,rowY(4)+15,330,55)){
        if(!modeChangeArmed){modeChangeArmed=true;return true;}
        modeChangeArmed=false;
        if(!saveDemoModeForRestart(!isDemoMode())){
            drawHeader("Mode change failed");
            UI::text("Could not save mode. Try again.",screenWidth/2,300,
                     Text::Title,UI::mauve(),screenWidth-60,Align::Center);
            delay(1500);return true;
        }
        M5.Speaker.stop();
        drawHeader("Switching mode");
        UI::text("Restarting...",screenWidth/2,300,Text::Title,UI::mauve(),screenWidth-60,Align::Center);
        delay(500);ESP.restart();return true;
    }
    modeChangeArmed=false;
    if(UI::hit(x,y,control,rowY(0)+15,68,55))
        setVolumePercent(static_cast<int>(getSettings().volumePercent)-10);
    else if(UI::hit(x,y,right-68,rowY(0)+15,68,55))
        setVolumePercent(static_cast<int>(getSettings().volumePercent)+10);
    else if(UI::hit(x,y,MARGIN,rowY(1),screenWidth-2*MARGIN,SETTING_H)){
        wifiSettingsOpen=true;openWiFiSettings();return true;
    }else if(UI::hit(x,y,MARGIN,rowY(2),screenWidth-2*MARGIN,SETTING_H))
        setWorkMode(!getSettings().workMode);
    else if(UI::hit(x,y,MARGIN,rowY(3),screenWidth-2*MARGIN,SETTING_H))
        setMuted(!getSettings().muted);
    else return false;
    applySoundSettings();return true;
}

static void drawWorkMode(){
    M5.Display.fillScreen(UI::cream());
    drawHeaderClock();drawWiFiStatus();
    UI::text(isDemoMode()?"DEMO MODE":"LIVE MODE",screenWidth/2,10,Text::Small,UI::muted(),screenWidth/3-20,Align::Center);
    String clock=clockLabel("%I:%M %p");
    UI::text(clock.length()?clock:String("--:--"),screenWidth/2,137,Text::Hero,UI::mauve(),
             screenWidth-80,Align::Center);
    UI::icon(Icon::Moon,screenWidth/2,325,92,UI::mauve());
    UI::text("Work Mode",screenWidth/2,386,Text::Big,UI::ink(),screenWidth-100,Align::Center);
    UI::text("Alerts silenced. Sales still tracked.",screenWidth/2,463,Text::Title,UI::muted(),
             screenWidth-100,Align::Center);
    UI::button("Exit Work Mode",screenWidth/2-185,557,370,65,true);
}
static void drawSaleAlert(){
    M5.Display.fillScreen(UI::cream());
    drawHeaderClock();drawWiFiStatus();
    UI::text(isDemoMode()?"DEMO MODE":"LIVE MODE",screenWidth/2,10,Text::Small,UI::muted(),screenWidth/3-20,Align::Center);
    // A simple celebratory accent, drawn locally without large image assets.
    uint16_t colors[]={UI::mauve(),UI::darkGold(),UI::darkSage()};
    const int leftX[]={86,151,226,318,404}, leftY[]={112,252,382,525,187};
    for(int i=0;i<5;i++){
        int x=leftX[i],y=leftY[i];
        M5.Display.fillRoundRect(x,y,14,23,4,colors[i%3]);
        M5.Display.fillRoundRect(screenWidth-x-14,y+27,14,23,4,colors[(i+1)%3]);
    }
    UI::icon(Icon::Bell,screenWidth/2,163,102,UI::darkGold());
    UI::card(screenWidth/2-249,230,498,78,UI::paleBlush());
    UI::text(saleAlertEvent.timestamp.length()?"New Sale!":"Preview sale!",screenWidth/2,247,Text::Big,UI::ink(),470,Align::Center);
    UI::text(platformLabel(saleAlertEvent.platform),screenWidth/2,335,Text::Title,UI::mauve(),
             screenWidth-140,Align::Center);
    UI::text(saleAlertEvent.itemName,screenWidth/2,390,Text::Title,UI::ink(),
             screenWidth-160,Align::Center);
    UI::text(formatMoney(saleAlertEvent.amountCents),screenWidth/2,456,Text::Hero,UI::darkSage(),
             screenWidth-100,Align::Center);
    UI::button("Dismiss",screenWidth/2-140,607,280,58);
}

void drawCurrentScreen(){
    if(getSettings().workMode){drawWorkMode();return;}
    if(saleAlertVisible){drawSaleAlert();return;}
    switch(getCurrentScreen()){
        case SaleBellScreen::Home: drawDashboard();break;
        case SaleBellScreen::Activity: drawActivityScreen();break;
        case SaleBellScreen::Reports: drawReportsScreen();break;
        case SaleBellScreen::Records: drawRecordsScreen();break;
        case SaleBellScreen::Closet: drawClosetScreen();break;
        case SaleBellScreen::Settings:
            if(wifiSettingsOpen)drawWiFiSettings();
            else if(accountSetupOpen)drawAccountSetupScreen();
            else drawSettingsScreen();
            break;
    }
    drawNavigationBar();
}

// Normalize UTC timestamp fractions so dates with and without milliseconds
// sort consistently, even when older events arrive during a recovery.
String sortableTimestamp(String timestamp) {
    if (timestamp.endsWith("Z")) timestamp.remove(timestamp.length() - 1);
    if (timestamp.length() == 19) timestamp += ".";
    if (timestamp.length() >= 20 && timestamp[19] == '.') {
        while (timestamp.length() < 29) timestamp += '0';
    }
    return timestamp;
}

// Keep the newest events visible, even if historical pages arrive out of order.
bool rememberActivity(const MarketplaceEvent& event, bool historical) {
    int position = 0;
    if (event.timestamp.length() > 0) {
        String key = sortableTimestamp(event.timestamp);
        while (position < recentEventCount) {
            const String& existing = recentEvents[position].timestamp;
            if (existing.length() == 0) {
                if (!historical) break;
            } else if (key.compareTo(sortableTimestamp(existing)) >= 0) {
                break;
            }
            position++;
        }
    }
    if (position >= MAX_RECENT_EVENTS) return false;
    if (recentEventCount < MAX_RECENT_EVENTS) recentEventCount++;
    for (int i = recentEventCount - 1; i > position; i--) {
        recentEvents[i] = recentEvents[i - 1];
    }
    recentEvents[position] = event;
    return position == 0;
}

void handleMarketplaceEvent(MarketplaceEvent event, bool historical) {
    if (event.type == "sale") {
        salesTotalCents += event.amountCents;
    } else if (event.type == "offer") {
        offerCount++;
    } else if (event.type == "message") {
        messageCount++;
    } else {
        return;
    }

    if (rememberActivity(event, historical)) {
        latestActivity = String("New ") + platformLabel(event.platform) + " " + event.type;
        latestDetails = event.type == "message"
            ? "You received a new message"
            : event.itemName + " - " + formatMoney(event.amountCents);
    }

    // Recovered and restored notifications are silent.
    if (isRestoringHistory || historical) return;

    if (event.type == "sale" && !getSettings().workMode) {
        saleAlertEvent = event;
        saleAlertVisible = true;
        saleAlertStarted = millis();
    }
    drawCurrentScreen();
    if (notificationsAudible()) {
        if (event.type == "sale") playSaleSound();
        else if (event.type == "offer") playOfferSound();
        else if (event.type == "message") playMessageSound();
    }
}

// Local simulations update the active Demo report in RAM only.
// They never use the cloud/storage handler and are discarded on restart.
void simulateEvent() {
    if (!isDemoMode()) return;
    int eventType = eventCount % 4;
    eventCount++;
    String eventId = "evt-" + String(eventCount);
    if (eventType == 0) {
        MarketplaceEvent event = {eventId, "poshmark", "sale", "Vintage Denim Jacket", 4500, ""};
        recordPreviewSale(event);
        handleMarketplaceEvent(event, false);
        printSalesReport();
    } else if (eventType == 1) {
        MarketplaceEvent event = {eventId, "depop", "offer", "Black Shoulder Bag", 3200, ""};
        handleMarketplaceEvent(event, false);
    } else if (eventType == 2) {
        MarketplaceEvent event = {eventId, "vinted", "message", "", 0, ""};
        handleMarketplaceEvent(event, false);
    } else {
        MarketplaceEvent event = {eventId, "ebay", "sale", "Vintage Leather Jacket", 6500, ""};
        recordPreviewSale(event);
        handleMarketplaceEvent(event, false);
        printSalesReport();
    }
}

bool handleCloudMarketplaceEvent(MarketplaceEvent event, bool recovered) {
    if (hasSavedMarketplaceEvent(event)) {
        if (!recovered) Serial.println("Duplicate marketplace event ignored");
        return true;
    }
    if (!saveMarketplaceEvent(event)) {
        Serial.println("Cloud event could not be saved");
        return false;
    }
    recordReportEvent(event);
    handleMarketplaceEvent(event, recovered);
    if (recovered) {
        Serial.printf("Recovered marketplace event: %s %s\n",
                      event.platform.c_str(), event.type.c_str());
        drawCurrentScreen();
    }
    printSalesReport();
    return true;
}

void handleRestoredMarketplaceEvent(MarketplaceEvent event) {
    recordReportEvent(event);
    handleMarketplaceEvent(event, true);
}

void setup(){
    auto cfg=M5.config();
    M5.begin(cfg);
    Serial.begin(115200);
    initializeSettings();
    Serial.println(isDemoMode()?"Active data mode: DEMO":"Active data mode: LIVE");
    applySoundSettings();
    M5.Display.setRotation(3);
    screenWidth=M5.Display.width();
    screenHeight=M5.Display.height();
    refreshBatteryStatus(true);

    initializeCloset();
    initializeReports();
    if(initializeStorage()){
        isRestoringHistory=true;
        restoreMarketplaceEvents(handleRestoredMarketplaceEvent);
        isRestoringHistory=false;
    }
    drawCurrentScreen();
    connectWiFi();
    setupCloud(handleCloudMarketplaceEvent);
}

void loop(){
    M5.update();
    bool batteryChanged=refreshBatteryStatus(false);
    bool wifiChanged=updateWiFiStatus();
    bool scanChanged=updateWiFiSettings();
    if(getCurrentScreen()==SaleBellScreen::Settings && wifiSettingsOpen &&
       !getSettings().workMode && !saleAlertVisible){
        if(wifiChanged||scanChanged)drawCurrentScreen();
        else if(batteryChanged)drawWiFiStatus();
    }else if(wifiChanged||batteryChanged)drawWiFiStatus();
    if(!wifiChangeInProgress())updateCloud();

    if(saleAlertVisible && millis()-saleAlertStarted>=SALE_ALERT_MS){
        saleAlertVisible=false;drawCurrentScreen();
    }

    static bool initialReportPrinted=false;
    static time_t lastMinute=-1;
    time_t minute=time(nullptr)/60;
    if(minute!=lastMinute){
        lastMinute=minute;
        SalesReport report=getSalesReport();
        if(!initialReportPrinted&&report.clockReady){printSalesReport();initialReportPrinted=true;}
        SaleBellScreen screen=getCurrentScreen();
        if(getSettings().workMode || (!saleAlertVisible &&
            (screen==SaleBellScreen::Home||screen==SaleBellScreen::Reports||
             screen==SaleBellScreen::Records||screen==SaleBellScreen::Closet)))
            drawCurrentScreen();
        else drawHeaderClock();
    }

    auto touch=M5.Touch.getDetail();
    if(touch.wasPressed()){
        int x=touch.x,y=touch.y;
        if(getSettings().workMode){
            if(UI::hit(x,y,screenWidth/2-185,557,370,65)){
                setWorkMode(false);applySoundSettings();drawCurrentScreen();
            }
        }else if(saleAlertVisible){
            saleAlertVisible=false;drawCurrentScreen();
        }else if(handleNavigationTap(x,y)){
            modeChangeArmed=false;wifiSettingsOpen=false;accountSetupOpen=false;
            closeWiFiSettings();resetClosetView();
            if(getCurrentScreen()==SaleBellScreen::Activity)inboxPage=0;
            drawCurrentScreen();
        }else{
            switch(getCurrentScreen()){
                case SaleBellScreen::Home:{
                    int bw=(screenWidth-2*MARGIN-20)/2;
                    if(UI::hit(x,y,MARGIN,HOME_ACTION_Y,bw,HOME_ACTION_HEIGHT)){
                        if(isDemoMode())simulateEvent();
                        else{setCurrentScreen(SaleBellScreen::Activity);inboxPage=0;drawCurrentScreen();}
                    }else if(UI::hit(x,y,MARGIN+bw+20,HOME_ACTION_Y,bw,HOME_ACTION_HEIGHT)){
                        setMuted(!getSettings().muted);applySoundSettings();drawCurrentScreen();
                    }else if(UI::hit(x,y,screenWidth-MARGIN-255,330,255,52)){
                        setCurrentScreen(SaleBellScreen::Activity);inboxPage=0;drawCurrentScreen();
                    }
                    break;
                }
                case SaleBellScreen::Activity: if(handleInboxTap(x,y))drawCurrentScreen();break;
                case SaleBellScreen::Reports: if(handleReportsTap(x,y))drawCurrentScreen();break;
                case SaleBellScreen::Records:
                    if(UI::hit(x,y,MARGIN,132,175,46)){
                        setCurrentScreen(SaleBellScreen::Reports);drawCurrentScreen();
                    }break;
                case SaleBellScreen::Closet: if(handleClosetTap(x,y))drawCurrentScreen();break;
                case SaleBellScreen::Settings:
                    if(wifiSettingsOpen){
                        if(wifiSettingsBackTapped(x,y)){
                            closeWiFiSettings();wifiSettingsOpen=false;drawCurrentScreen();
                        }else if(handleWiFiSettingsTap(x,y))drawCurrentScreen();
                    }else if(accountSetupOpen){
                        if(UI::hit(x,y,MARGIN,64,230,47)){
                            accountSetupOpen=false;drawCurrentScreen();
                        }else{
                            const int tabW=(screenWidth-2*MARGIN-16)/2;
                            if(UI::hit(x,y,MARGIN,133,tabW,48)){
                                setupEbaySelected=false;drawCurrentScreen();
                            }else if(UI::hit(x,y,MARGIN+tabW+16,133,tabW,48)){
                                setupEbaySelected=true;drawCurrentScreen();
                            }
                        }
                    }else if(handleSettingsTap(x,y))drawCurrentScreen();
                    break;
            }
        }
    }
    delay(10);
}
