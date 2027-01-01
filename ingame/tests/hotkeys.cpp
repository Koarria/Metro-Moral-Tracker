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
    assert(argc==2||argc==3);
    std::ifstream input(argv[1],std::ios::binary);
    assert(input.is_open());
    std::string sample((std::istreambuf_iterator<char>(input)),{});
    // Accommodate Git checkout converting LF to CRLF.
    std::string normalized;for(char c:sample)if(c!='\r')normalized+=c;
    if(argc==2)assert(normalized==defaultIni);
    else{
        // The two-file Epic test ZIP carries all required license notices as
        // comment lines in the INI. Ensure these do not change the settings.
        assert(std::string_view(argv[2])=="--packaged");
        assert(sample.size()<16385);
        const std::string_view original(defaultIni);
        assert(normalized.compare(0,original.size(),original)==0);
        std::string_view tail(normalized);
        tail.remove_prefix(original.size());
        while(!tail.empty()){
            const auto nl=tail.find('\n');
            const auto line=trim(tail.substr(0,nl));
            assert(line.empty()||line.front()==';');
            if(nl==std::string_view::npos)break;
            tail.remove_prefix(nl+1);
        }
        const auto actual=parse_ini(sample);
        assert(actual.foundSection&&actual.foundPosition&&!actual.conflict&&!actual.invalidHints&&!actual.invalidHud&&!actual.invalidPosition);
        assert(actual.keys.hints==0x78&&actual.keys.hud==0x79&&actual.position==HudPosition::topLeft);
    }
    expect(defaultIni,0x78,0x79);assert(parse_ini(defaultIni).foundSection);
    expect("",0x78,0x79);
    expect("[Nothing]\nToggleHints=F8\nToggleHUD=F11",0x78,0x79);
    expect(" [ hotkeys ] \r\n togglehints = f8 ; comment\r\n togglehud = f11 # comment\r\n",0x77,0x7A);
    expect("[Hotkeys]\nToggleHints=Numpad8\nToggleHUD=Home",0x68,0x24);
    expect("[Hotkeys]\nToggleHints=K\nToggleHUD=0",0x4B,0x30);
    expect("[Hotkeys]\nToggleHints=0x77\nToggleHUD=0x7A",0x77,0x7A);
    expect("[Hotkeys]\nToggleHints=F8\n[Other]\nToggleHUD=F11",0x77,0x79);
    expect("[Hotkeys]\nToggleHints=F24\nToggleHUD=F1",0x87,0x70);
    expect("[Hotkeys]\nToggleHints=F25\nToggleHUD=F11",0x78,0x7A);
    auto invalid=parse_ini("[Hotkeys]\nToggleHints=F0\nToggleHUD=Ctrl+F10");
    assert(invalid.invalidHints&&invalid.invalidHud&&!invalid.conflict&&invalid.keys.hints==0x78&&invalid.keys.hud==0x79);
    auto collision=parse_ini("[Hotkeys]\nToggleHints=F8\nToggleHUD=0x77");
    assert(collision.conflict&&collision.keys.hints==0x78&&collision.keys.hud==0x79);
    collision=parse_ini("[Hotkeys]\nToggleHints=F10");
    assert(collision.conflict&&collision.keys.hints==0x78&&collision.keys.hud==0x79);
    collision=parse_ini("[Hotkeys]\nToggleHints=invalid\nToggleHUD=F9");
    assert(collision.invalidHints&&collision.conflict&&collision.keys.hints==0x78&&collision.keys.hud==0x79);
    expect("\xEF\xBB\xBF[Hotkeys]\nToggleHints=F8\nToggleHUD=F11",0x77,0x7A);
    const std::string utfSample="[Hotkeys]\r\nToggleHints=PageUp\r\nToggleHUD=PageDown\r\n";
    expect(utf16(utfSample,true),0x21,0x22);
    expect(utf16(utfSample,false),0x21,0x22);
    expect("[Hotkeys]\nToggleHints=\nToggleHUD=Delete\n",0x78,0x2E);
    expect("[Hotkeys]\nToggleHints=F8\nToggleHints=F7\nToggleHUD=F11",0x76,0x7A);
    for(int key=1;key<256;++key){
        const auto text=label(key);
        if(!text.empty())assert(parse_key(text)==key);
    }
    for(auto invalidKey:{"F01","F0","F99","F-1","F11x","0x01","0xZZ","0x100","Ctrl+F9","Numpad10","Numpad",""})
        assert(parse_key(invalidKey)==0);
    assert(help({0x77,0x7A})==METRO_TEXT("F8 Hinweise  |  F11 HUD","F8 Hints  |  F11 HUD"));
    assert(help({})==METRO_TEXT("F9 Hinweise  |  F10 HUD","F9 Hints  |  F10 HUD"));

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
    assert(bad.foundPosition&&bad.invalidPosition&&bad.position==Position::topLeft&&bad.keys.hud==0x7A);
    const auto independent=parse_ini("[HUD]\nPosition=TopRight\n[Hotkeys]\nToggleHints=F10");
    assert(independent.conflict&&independent.position==Position::topRight);
    assert(parse_ini("[Hotkeys]\nPosition=TopRight").position==Position::topLeft);
    assert(parse_ini("[HUD]\nToggleHints=F8\nPosition=TopRight").keys.hints==0x78);
    assert(parse_ini("[HUD]\nPosition=TopRight\nPosition=TopLeft").position==Position::topLeft);
    assert(parse_ini("[HUD]\nPosition=TopRight\nPosition=").invalidPosition);
    assert(parse_ini("[Other]\nPosition=TopRight").position==Position::topLeft);
    assert(parse_ini("[HUD]\nPosition=TopRight\n[Other]\nPosition=TopLeft").position==Position::topRight);
    assert(std::string(position_name(Position::topRight))=="TopRight");
    assert(std::string(position_name(Position::topLeft))=="TopLeft");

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
