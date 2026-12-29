#include "hotkeys.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace hotkeys;
static void expect(std::string_view text,int hints,int hud){
    auto r=parse_ini(text);assert(r.keys.hints==hints&&r.keys.hud==hud);
}
static std::string utf16(std::string_view s,bool little){
    std::string result=little?"\xFF\xFE":"\xFE\xFF";
    for(char c:s){
        if(little){result+=c;result+='\0';}
        else {result+='\0';result+=c;}
    }
    return result;
}
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream input(argv[1],std::ios::binary);
    assert(input.is_open());
    std::string sample((std::istreambuf_iterator<char>(input)),{});
    // Accommodate Git checkout converting LF to CRLF.
    std::string normalized;for(char c:sample)if(c!='\r')normalized+=c;
    assert(normalized==defaultIni);
    expect(defaultIni,0x7A,0x79);assert(parse_ini(defaultIni).foundSection);
    expect("",0x7A,0x79);
    expect("[Nothing]\nToggleHints=F8\nToggleHUD=F11",0x7A,0x79);
    expect(" [ hotkeys ] \r\n togglehints = f8 ; comment\r\n togglehud = f11 # comment\r\n",0x77,0x7A);
    expect("[Hotkeys]\nToggleHints=Numpad8\nToggleHUD=Home",0x68,0x24);
    expect("[Hotkeys]\nToggleHints=K\nToggleHUD=0",0x4B,0x30);
    expect("[Hotkeys]\nToggleHints=0x77\nToggleHUD=0x7A",0x77,0x7A);
    expect("[Hotkeys]\nToggleHints=F8\n[Other]\nToggleHUD=F11",0x77,0x79);
    expect("[Hotkeys]\nToggleHints=F24\nToggleHUD=F1",0x87,0x70);
    expect("[Hotkeys]\nToggleHints=F25\nToggleHUD=F11",0x7A,0x79);
    auto invalid=parse_ini("[Hotkeys]\nToggleHints=F0\nToggleHUD=Ctrl+F10");
    assert(invalid.invalidHints&&invalid.invalidHud&&!invalid.conflict&&invalid.keys.hints==0x7A&&invalid.keys.hud==0x79);
    auto collision=parse_ini("[Hotkeys]\nToggleHints=F8\nToggleHUD=0x77");
    assert(collision.conflict&&collision.keys.hints==0x7A&&collision.keys.hud==0x79);
    collision=parse_ini("[Hotkeys]\nToggleHints=F10");
    assert(collision.conflict&&collision.keys.hints==0x7A&&collision.keys.hud==0x79);
    collision=parse_ini("[Hotkeys]\nToggleHints=invalid\nToggleHUD=F9");
    assert(collision.invalidHints&&collision.invalidHud&&!collision.conflict&&collision.keys.hints==0x7A&&collision.keys.hud==0x79);
    expect("\xEF\xBB\xBF[Hotkeys]\nToggleHints=F8\nToggleHUD=F11",0x77,0x7A);
    const std::string utfSample="[Hotkeys]\r\nToggleHints=PageUp\r\nToggleHUD=PageDown\r\n";
    expect(utf16(utfSample,true),0x21,0x22);
    expect(utf16(utfSample,false),0x21,0x22);
    expect("[Hotkeys]\nToggleHints=\nToggleHUD=Delete\n",0x7A,0x2E);
    expect("[Hotkeys]\nToggleHints=F8\nToggleHints=F7\nToggleHUD=F11",0x76,0x7A);
    for(int key=1;key<256;++key){
        const auto text=label(key);
        if(!text.empty())assert(parse_key(text)==key);
    }
    for(auto invalidKey:{"F01","F0","F99","F-1","F11x","0x01","0xZZ","0x100","Ctrl+F9","Numpad10","Numpad",""})
        assert(parse_key(invalidKey)==0);
    assert(help({0x77,0x7A})==METRO_TEXT("F8 Hinweise  |  F11 HUD","F8 Hints  |  F11 HUD"));
    assert(help({})==METRO_TEXT("F11 Hinweise  |  F10 HUD","F11 Hints  |  F10 HUD"));

    // HUD alignment is independent of the two hotkeys and is backward compatible.
    using Position=HudPosition;
    assert(parse_ini(defaultIni).position==Position::topLeft&&parse_ini(defaultIni).foundPosition);
    const auto old=parse_ini("[Hotkeys]\nToggleHints=F8\nToggleHUD=F11");
    assert(!old.foundPosition&&!old.invalidPosition&&old.position==Position::topLeft);
    assert(old.keys.hints==0x77&&old.keys.hud==0x7A);
    const std::string mixed="[Hotkeys]\r\nToggleHints=F8\r\nToggleHUD=F11\r\n"
        "[ hud ]\r\n position = tOpRiGhT ; comment\r\n";
    for(const auto& str:{mixed,std::string("\xEF\xBB\xBF")+mixed,utf16(mixed,true),utf16(mixed,false)}){
        const auto r=parse_ini(str);
        assert(r.foundPosition&&!r.invalidPosition&&r.position==Position::topRight);
        assert(r.keys.hints==0x77&&r.keys.hud==0x7A);
    }
    const auto bad=parse_ini("[HUD]\nPosition=BottomRight\n[Hotkeys]\nToggleHUD=F11");
    assert(bad.foundPosition&&bad.invalidPosition&&bad.position==Position::topLeft&&bad.keys.hud==0x79);
    const auto independent=parse_ini("[HUD]\nPosition=TopRight\n[Hotkeys]\nToggleHints=F10");
    assert(independent.conflict&&independent.position==Position::topRight);
    assert(parse_ini("[Hotkeys]\nPosition=TopRight").position==Position::topLeft);
    assert(parse_ini("[HUD]\nToggleHints=F8\nPosition=TopRight").keys.hints==0x7A);
    assert(parse_ini("[HUD]\nPosition=TopRight\nPosition=TopLeft").position==Position::topLeft);
    assert(parse_ini("[HUD]\nPosition=TopRight\nPosition=").invalidPosition);
    assert(parse_ini("[Other]\nPosition=TopRight").position==Position::topLeft);
    assert(parse_ini("[HUD]\nPosition=TopRight\n[Other]\nPosition=TopLeft").position==Position::topRight);
    assert(std::string(position_name(Position::topRight))=="TopRight");
    assert(std::string(position_name(Position::topLeft))=="TopLeft");

    auto custom=parse_ini("[Hotkeys]\nToggleHints=PageUp\nPageNext=F8\n[HUD]\nScalePercent=120");
    assert(custom.scale==120&&custom.keys.hints==0x21&&custom.keys.hud==0x79);
    assert(parse_ini("[HUD]\nScalePercent=500").scale==100);
    assert(parse_ini("[HUD]\nScalePercent=95").scale==95);
    // M01-M03 legacy defaults migrate without changing other preferences.
    auto migrated=parse_ini("[Hotkeys]\nToggleHints=F9\nToggleHUD=F10\nPagePrevious=PageUp\nPageNext=PageDown\n[HUD]\nPosition=TopRight\nScalePercent=120");
    assert(migrated.keys.hints==0x7A&&migrated.keys.hud==0x79&&migrated.scale==120&&migrated.position==Position::topRight);
    expect("[Hotkeys]\nToggleHints=F11\nToggleHUD=F9",0x7A,0x79);
    expect("[Hotkeys]\nToggleHUD=F11",0x7A,0x79);
    // Same foreground, rising-edge and hold behavior as existing loader.
    bool hintsHeld=false,hudHeld=false,hints=false,hud=true;
    if(pressed(hintsHeld,true,true))hints=!hints;
    assert(hints&&hud);
    if(pressed(hintsHeld,true,true))hints=!hints;
    assert(hints&&hud); // no repeat while held
    assert(!pressed(hintsHeld,false,true));
    if(pressed(hintsHeld,true,true))hints=!hints;
    assert(!hints&&hud);
    assert(!pressed(hudHeld,true,false)); // pressed in background
    assert(!pressed(hudHeld,true,true));  // held while switching foreground
    assert(!pressed(hudHeld,false,true));
    if(pressed(hudHeld,true,true))hud=!hud;
    assert(!hud&&!hints);
    std::cout<<"INI parser, HUD position, hotkeys, template, encoding, collision and press-latch tests passed\n";
}
