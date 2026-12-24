#include <M5Unified.h>
#include "saleBellNavigation.h"
#include "saleBellUI.h"

static SaleBellScreen currentScreen = SaleBellScreen::Home;
static constexpr int NAV_HEIGHT=80;
static constexpr int COUNT=5;
static const SaleBellScreen tabs[]={SaleBellScreen::Home,SaleBellScreen::Activity,
    SaleBellScreen::Closet,SaleBellScreen::Reports,SaleBellScreen::Settings};
static const char* const labels[]={"Home","Inbox","Closet","Reports","Settings"};
static const UI::Icon icons[]={UI::Icon::Home,UI::Icon::Inbox,UI::Icon::Closet,
    UI::Icon::Chart,UI::Icon::Settings};

SaleBellScreen getCurrentScreen(){return currentScreen;}
void setCurrentScreen(SaleBellScreen screen){currentScreen=screen;}

void drawNavigationBar(){
    int w=M5.Display.width(), y=M5.Display.height()-NAV_HEIGHT;
    M5.Display.fillRect(0,y,w,NAV_HEIGHT,UI::paper());
    M5.Display.drawLine(0,y,w-1,y,UI::line());
    for(int i=0;i<COUNT;i++){
        int left=i*w/COUNT,right=(i+1)*w/COUNT,cx=(left+right)/2;
        bool selected=tabs[i]==currentScreen ||
            (tabs[i]==SaleBellScreen::Reports && currentScreen==SaleBellScreen::Records);
        if(selected)UI::card(left+10,y+5,right-left-20,NAV_HEIGHT-10,UI::mauve());
        uint16_t color=selected?UI::white():UI::mauve();
        UI::icon(icons[i],cx,y+27,35,color);
        UI::text(labels[i],cx,y+48,UI::Text::Small,color,right-left-25,UI::Align::Center);
    }
}
bool handleNavigationTap(int x,int y){
    int w=M5.Display.width(),h=M5.Display.height();
    if(x<0||x>=w||y<h-NAV_HEIGHT||y>=h)return false;
    for(int i=0;i<COUNT;i++){
        if(x<(i+1)*w/COUNT){currentScreen=tabs[i];return true;}
    }
    return false;
}
