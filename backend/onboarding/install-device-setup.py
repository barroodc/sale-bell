"""Add the Gmail setup QR entry to the existing Sale Bell sketch.
Run at repository root. The local deployment URL header stays out of Git.
"""
from pathlib import Path
import argparse
import re
import subprocess

def checked(cmd):
    return subprocess.check_output(cmd, text=True).strip()

def once(text, anchor, replacement):
    if text.count(anchor) != 1:
        raise ValueError(f"Expected exactly one matching sketch anchor: {anchor[:90]}")
    return text.replace(anchor, replacement, 1)

def install_screen(text):
    if "// SALEBELL_GMAIL_SETUP_V2" in text:
        return text
    if "// SALEBELL_GMAIL_SETUP_V1" in text:
        raise ValueError("Single-account screen already installed. Review before upgrading")
    text = once(text, '#include "saleBellUI.h"', '''#include "saleBellUI.h"

// SALEBELL_GMAIL_SETUP_V2
#if __has_include("saleBellSetupLink.h")
#include "saleBellSetupLink.h"
#else
#define SALEBELL_RESALE_SETUP_URL ""
#define SALEBELL_EBAY_SETUP_URL ""
#endif''')
    text = once(text, 'bool modeChangeArmed = false, wifiSettingsOpen = false;',
        'bool modeChangeArmed = false, wifiSettingsOpen = false;\nbool accountSetupOpen = false;\nbool setupEbaySelected = false;')
    text = once(text, 'void drawSettingsScreen(){\n    drawHeader("Settings");',
        '''void drawAccountSetupScreen(){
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
    UI::button("Connect Gmail >",MARGIN,64,230,47,true);''')
    text = once(text, 'bool handleSettingsTap(int x,int y){\n    int right=',
        '''bool handleSettingsTap(int x,int y){
    if(UI::hit(x,y,MARGIN,64,230,47)){
        accountSetupOpen=true;setupEbaySelected=false;modeChangeArmed=false;return true;
    }
    int right=''')
    text = once(text, 'if(wifiSettingsOpen)drawWiFiSettings();else drawSettingsScreen();break;',
        '''if(wifiSettingsOpen)drawWiFiSettings();
            else if(accountSetupOpen)drawAccountSetupScreen();
            else drawSettingsScreen();
            break;''')
    text = once(text, 'modeChangeArmed=false;wifiSettingsOpen=false;',
        'modeChangeArmed=false;wifiSettingsOpen=false;accountSetupOpen=false;')
    text = once(text, '''}else if(handleSettingsTap(x,y))drawCurrentScreen();
                    break;''',
        '''}else if(accountSetupOpen){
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
                    break;''')
    return text

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--sketch",type=Path,help="Use if the repository has multiple sketches.")
    parser.add_argument("--no-link",action="store_true",help="Install the screen without setting a live link.")
    args=parser.parse_args()
    root=Path(checked(["git","rev-parse","--show-toplevel"]))
    if args.sketch:
        sketch=args.sketch.resolve()
    else:
        files=[root/p for p in subprocess.check_output(["git","-C",str(root),"ls-files","-z"],text=True).split("\0")
               if Path(p).name=="sale_bell.ino"]
        if len(files)!=1:
            raise SystemExit("Could not uniquely identify sale_bell.ino. Use --sketch PATH.")
        sketch=files[0]
    if not sketch.is_file() or sketch.name!="sale_bell.ino" or not sketch.is_relative_to(root):
        raise SystemExit("Sketch must be the existing sale_bell.ino in this Git repository.")
    original=sketch.read_text()
    try:
        updated=install_screen(original)
    except ValueError as exc:
        raise SystemExit(str(exc)+"; nothing was changed.")
    if not args.no_link:
        resale=input("Paste the RESALE (Poshmark/Depop/Vinted) web app /exec URL: ").strip()
        ebay=input("Paste the EBAY web app /exec URL: ").strip()
        for link in (resale, ebay):
            if len(link)>160 or not re.fullmatch(r"https://script\.google\.com/macros/s/[A-Za-z0-9_-]+/exec",link):
                raise SystemExit("Not a supported Apps Script /exec URL; nothing was changed.")
        if resale==ebay:
            raise SystemExit("The two accounts need different deployment URLs; nothing was changed.")
        header=sketch.with_name("saleBellSetupLink.h")
        # Do not silently replace an existing nonmatching URL.
        new_header='#pragma once\n#define SALEBELL_RESALE_SETUP_URL "'+resale+'"\n#define SALEBELL_EBAY_SETUP_URL "'+ebay+'"\n'
        if header.exists() and header.read_text()!=new_header:
            raise SystemExit("A different local setup link already exists. Review it before replacing.")
        # Keep deployment URL out of commits, even though account authorization
        # remains enforced by the server. Do not modify the tracked .gitignore.
        exclude_path=Path(checked(["git","-C",str(root),"rev-parse","--git-path","info/exclude"]))
        if not exclude_path.is_absolute(): exclude_path=root/exclude_path
        exclude_path.parent.mkdir(parents=True,exist_ok=True)
        prior=exclude_path.read_text() if exclude_path.exists() else ""
        entry="/"+header.relative_to(root).as_posix()
        if entry not in prior.splitlines():
            with exclude_path.open("a") as f:f.write("\n"+entry+"\n")
        # Refuse a tracked header, which ignore rules cannot protect.
        tracked=subprocess.run(["git","-C",str(root),"ls-files","--error-unmatch",
            str(header.relative_to(root))],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        if tracked.returncode==0:raise SystemExit("Setup link header is already tracked. Stop and review.")
        header.write_text(new_header)
    if updated!=original:
        sketch.write_text(updated)
        print("Added Connect Gmail screen:",sketch.relative_to(root))
    else:
        print("Connect Gmail screen already installed.")
    print("Verify the sketch in Arduino IDE 2 before uploading. Do not erase flash.")

if __name__=="__main__":
    main()
