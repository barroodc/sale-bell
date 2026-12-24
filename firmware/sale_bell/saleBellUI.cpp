#include <M5Unified.h>
#include "saleBellUI.h"

namespace UI {
uint16_t cream()     { return M5.Display.color565(255,249,244); }
uint16_t paper()     { return M5.Display.color565(255,253,250); }
uint16_t blush()     { return M5.Display.color565(217,191,187); }
uint16_t paleBlush() { return M5.Display.color565(248,225,226); }
uint16_t mauve()     { return M5.Display.color565(137,86,108); }
uint16_t ink()       { return M5.Display.color565(64,40,49); }
uint16_t muted()     { return M5.Display.color565(111,90,97); }
uint16_t sage()      { return M5.Display.color565(222,235,216); }
uint16_t darkSage()  { return M5.Display.color565(65,102,79); }
uint16_t gold()      { return M5.Display.color565(252,235,200); }
uint16_t darkGold()  { return M5.Display.color565(136,94,23); }
uint16_t line()      { return M5.Display.color565(228,211,205); }
uint16_t white()     { return M5.Display.color565(255,255,255); }

bool hit(int x,int y,int left,int top,int w,int h) {
    return x>=left && x<left+w && y>=top && y<top+h;
}
void card(int x,int y,int w,int h,uint16_t fill,bool border) {
    M5.Display.fillRoundRect(x,y,w,h,18,fill);
    if(border) M5.Display.drawRoundRect(x,y,w,h,18,line());
}

static void font(Text size) {
    M5.Display.setTextSize(1);
    switch(size) {
        case Text::Small: M5.Display.setFont(&fonts::FreeSans9pt7b); break;
        case Text::Body: M5.Display.setFont(&fonts::FreeSans12pt7b); break;
        case Text::Label: M5.Display.setFont(&fonts::FreeSansBold12pt7b); break;
        case Text::Title: M5.Display.setFont(&fonts::FreeSansBold18pt7b); break;
        case Text::Big: M5.Display.setFont(&fonts::FreeSansBold24pt7b); break;
        case Text::Hero:
            M5.Display.setFont(&fonts::FreeSansBold24pt7b);
            M5.Display.setTextSize(2);
            break;
    }
}
static void fitted(String value,int x,int y,Text size,int maxWidth,Align align) {
    if(maxWidth<=0) return;
    font(size);
    while(size!=Text::Small && M5.Display.textWidth(value.c_str())>maxWidth) {
        size=static_cast<Text>(static_cast<int>(size)-1);
        font(size);
    }
    if (M5.Display.textWidth(value.c_str())>maxWidth) {
        String tail="...";
        while(value.length() && M5.Display.textWidth((value+tail).c_str())>maxWidth)
            value.remove(value.length()-1);
        value += tail;
        if(M5.Display.textWidth(value.c_str())>maxWidth) return;
    }
    M5.Display.setTextDatum(top_left);
    int actual=M5.Display.textWidth(value.c_str());
    if(align==Align::Center) x-=actual/2;
    else if(align==Align::Right) x-=actual;
    M5.Display.drawString(value.c_str(),x,y);
}
void text(const String& value,int x,int y,Text size,uint16_t color,int maxWidth,Align align) {
    M5.Display.setTextColor(color);
    fitted(value,x,y,size,maxWidth,align);
}
void legacyCenter(String value,int x,int y,int size,int maxWidth) {
    Text t=size>=5?Text::Big:size==4?Text::Title:size==3?Text::Label:Text::Small;
    fitted(value,x,y,t,maxWidth,Align::Center);
}
void button(const String& label,int x,int y,int w,int h,bool primary) {
    card(x,y,w,h,primary?mauve():paper(),!primary);
    text(label,x+w/2,y+(h-24)/2,Text::Label,primary?white():mauve(),w-24,Align::Center);
}

void icon(Icon kind,int cx,int cy,int size,uint16_t color) {
    // Draw original, lightweight line icons with relative 32-point geometry.
    auto px=[&](int x){return cx-size/2+x*size/32;};
    auto py=[&](int y){return cy-size/2+y*size/32;};
    int stroke=size>=42?3:2;
    auto ln=[&](int x1,int y1,int x2,int y2) {
        for(int dx=0;dx<stroke;dx++) {
            M5.Display.drawLine(px(x1)+dx,py(y1),px(x2)+dx,py(y2),color);
            M5.Display.drawLine(px(x1),py(y1)+dx,px(x2),py(y2)+dx,color);
        }
    };
    auto ring=[&](int x,int y,int r) {
        int radius=r*size/32;
        for(int i=0;i<stroke && radius-i>0;i++) M5.Display.drawCircle(px(x),py(y),radius-i,color);
    };
    auto rect=[&](int x,int y,int w,int h) {
        ln(x,y,x+w,y);ln(x+w,y,x+w,y+h);ln(x+w,y+h,x,y+h);ln(x,y+h,x,y);
    };
    switch(kind) {
        case Icon::Home:
            ln(2,14,16,3);ln(16,3,30,14);ln(6,13,6,29);ln(26,13,26,29);
            ln(6,29,12,29);ln(20,29,26,29);ln(12,29,12,20);ln(20,20,20,29);ln(12,20,20,20);break;
        case Icon::Inbox:
            rect(3,7,26,20);ln(3,7,16,18);ln(16,18,29,7);break;
        case Icon::Closet:
            ln(12,7,14,4);ln(14,4,18,4);ln(18,4,20,7);ln(20,7,16,12);
            ln(16,12,2,24);ln(2,24,30,24);ln(30,24,16,12);break;
        case Icon::Chart:
            rect(4,17,5,12);rect(13,10,5,19);rect(22,3,5,26);break;
        case Icon::Settings:
            ring(16,16,9);ring(16,16,4);
            for(int i=0;i<4;i++) {
                if(i==0) {ln(16,1,16,7);ln(16,25,16,31);}
                if(i==1) {ln(1,16,7,16);ln(25,16,31,16);}
                if(i==2) {ln(5,5,9,9);ln(23,23,27,27);}
                if(i==3) {ln(5,27,9,23);ln(23,9,27,5);}
            } break;
        case Icon::Bell:
            ring(16,3,2);ln(10,5,6,12);ln(6,12,6,21);ln(6,21,2,26);
            ln(2,26,30,26);ln(30,26,26,21);ln(26,21,26,12);ln(26,12,22,5);
            ln(10,5,22,5);ring(16,28,2);break;
        case Icon::Coin:
            ring(10,17,8);ring(21,11,8);ln(21,14,21,23);ln(16,26,27,26);break;
        case Icon::Tag:
        case Icon::Offer:
            ln(3,4,18,4);ln(18,4,29,15);ln(29,15,15,29);ln(15,29,3,17);ln(3,17,3,4);ring(10,10,2);
            if(kind==Icon::Offer){ln(13,15,21,20);ln(21,15,13,20);}break;
        case Icon::Message:
            rect(3,5,26,20);ln(8,25,5,30);ln(5,30,16,25);
            for(int i=0;i<3;i++) M5.Display.fillCircle(px(10+i*6),py(15),stroke,color);
            break;
        case Icon::Trophy:
            ln(8,4,24,4);ln(8,4,8,14);ln(24,4,24,14);ln(8,14,16,20);ln(24,14,16,20);
            ln(16,20,16,27);ln(8,28,24,28);ln(8,8,3,8);ln(3,8,3,14);ln(3,14,8,14);
            ln(24,8,29,8);ln(29,8,29,14);ln(29,14,24,14);break;
        case Icon::Moon:
            M5.Display.fillCircle(px(15),py(16),size*12/32,color);
            M5.Display.fillCircle(px(21),py(10),size*10/32,cream());break;
        case Icon::Wifi:
            ln(2,10,16,4);ln(16,4,30,10);ln(7,16,16,12);ln(16,12,25,16);
            ln(12,22,16,20);ln(16,20,20,22);M5.Display.fillCircle(px(16),py(27),stroke,color);break;
        case Icon::Volume:
            rect(2,11,5,10);ln(7,11,16,4);ln(16,4,16,28);ln(16,28,7,21);
            ln(21,11,25,16);ln(25,16,21,21);ln(26,6,31,16);ln(31,16,26,26);break;
        case Icon::Check: ln(4,17,13,26);ln(13,26,29,6);break;
    }
}
} // namespace UI
