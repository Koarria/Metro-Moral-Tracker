#pragma once
#include "metro_text.h"
#include <string>
#include <string_view>
#include <utility>

// Windows virtual-key codes, independent of Windows headers for portable tests.
namespace hotkeys {
struct Keys { int hints=0x78, hud=0x79, previous=0x21, next=0x22; }; // F9 / F10
enum class HudPosition { topLeft, topRight };
struct Settings { Keys keys; HudPosition position=HudPosition::topLeft; int scale=100; };
inline constexpr const char* position_name(HudPosition p){
    return p==HudPosition::topRight?"TopRight":"TopLeft";
}
inline constexpr char iniName[]="MetroExodusMoralTracker.ini";
inline constexpr char defaultIni[]=
    "; Metro Exodus Moral Tracker - M03\n"
    "; F9: Hinweise, F10: HUD, PageUp/PageDown: Seiten. Spiel nach Aenderungen neu starten.\n"
    "[Hotkeys]\n"
    "ToggleHints=F9\n"
    "ToggleHUD=F10\n"
    "PagePrevious=PageUp\n"
    "PageNext=PageDown\n"
    "\n"
    "[HUD]\n"
    "Position=TopLeft\n"
    "ScalePercent=100\n"
    "\n"
    "[Development]\n"
    "; Kleine lokale Testdatei, keine Spielstand-/Moral- oder Speicherdaten.\n"
    "Diagnostics=1\n";
inline std::string_view trim(std::string_view s){
    constexpr auto whitespace=" \t\r\n";
    auto first=s.find_first_not_of(whitespace);
    if(first==std::string_view::npos)return {};
    return s.substr(first,s.find_last_not_of(whitespace)-first+1);
}
inline std::string upper(std::string_view s){
    std::string out(s);
    for(auto& c:out)if(c>='a'&&c<='z')c=static_cast<char>(c-'a'+'A');
    return out;
}
inline constexpr std::pair<const char*,int> named[]={
    {"ESCAPE",0x1B},{"TAB",0x09},{"ENTER",0x0D},{"BACKSPACE",0x08},
    {"SPACE",0x20},{"PAGEUP",0x21},{"PAGEDOWN",0x22},{"END",0x23},
    {"HOME",0x24},{"LEFT",0x25},{"UP",0x26},{"RIGHT",0x27},{"DOWN",0x28},
    {"INSERT",0x2D},{"DELETE",0x2E},{"PAUSE",0x13},
    {"NUMPADMULTIPLY",0x6A},{"NUMPADADD",0x6B},{"NUMPADSUBTRACT",0x6D},
    {"NUMPADDECIMAL",0x6E},{"NUMPADDIVIDE",0x6F}
};
inline std::string label(int key){
    if(key>=0x70&&key<=0x87)return "F"+std::to_string(key-0x70+1);
    if((key>='A'&&key<='Z')||(key>='0'&&key<='9'))return std::string(1,static_cast<char>(key));
    if(key>=0x60&&key<=0x69)return "Numpad"+std::to_string(key-0x60);
    switch(key){
        case 0x1B:return "Esc";case 0x09:return "Tab";case 0x0D:return "Enter";
        case 0x08:return "Backspace";case 0x20:return "Space";case 0x21:return "PageUp";
        case 0x22:return "PageDown";case 0x23:return "End";case 0x24:return "Home";
        case 0x25:return "Left";case 0x26:return "Up";case 0x27:return "Right";
        case 0x28:return "Down";case 0x2D:return "Insert";case 0x2E:return "Delete";
        case 0x13:return "Pause";case 0x6A:return "Numpad*";case 0x6B:return "Numpad+";
        case 0x6D:return "Numpad-";case 0x6E:return "Numpad.";case 0x6F:return "Numpad/";
        default:return {};
    }
}
inline int parse_key(std::string_view value){
    auto s=upper(trim(value));
    if(s.size()==1&&((s[0]>='A'&&s[0]<='Z')||(s[0]>='0'&&s[0]<='9')))return s[0];
    if(s.size()>=2&&s.size()<=3&&s[0]=='F'&&s[1]>='1'&&s[1]<='9'){
        int n=s[1]-'0';
        if(s.size()==3){if(s[2]<'0'||s[2]>'9')return 0;n=n*10+s[2]-'0';}
        if(n<=24)return 0x70+n-1;
    }
    if(s.size()==7&&s.compare(0,6,"NUMPAD")==0&&s[6]>='0'&&s[6]<='9')return 0x60+s[6]-'0';
    if(s=="ESC")return 0x1B;
    if(s=="PGUP")return 0x21;
    if(s=="PGDN")return 0x22;
    if(s=="RETURN")return 0x0D;
    if(s=="DEL")return 0x2E;
    if(s=="INS")return 0x2D;
    if(s=="NUMPAD*")return 0x6A;
    if(s=="NUMPAD+")return 0x6B;
    if(s=="NUMPAD-")return 0x6D;
    if(s=="NUMPAD.")return 0x6E;
    if(s=="NUMPAD/")return 0x6F;
    for(const auto& item:named)if(s==item.first)return item.second;
    // Allow unambiguous hexadecimal VK codes for the supported keys.
    if(s.size()>=3&&s.size()<=4&&s.compare(0,2,"0X")==0){
        int n=0;
        for(std::size_t i=2;i<s.size();++i){
            char c=s[i];int digit=c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;
            if(digit<0)return 0;
            n=n*16+digit;
        }
        if(!label(n).empty())return n;
    }
    return 0;
}
struct ParseResult : Settings {
    bool foundSection=false, invalidHints=false, invalidHud=false, conflict=false;
    bool foundPosition=false, invalidPosition=false;
};
inline ParseResult parse_ini(std::string_view bytes){
    // Accept UTF-8 (with or without BOM) and UTF-16 (Windows legacy editor).
    // Only ASCII keys/sections/values are meaningful; non-ASCII comments are harmless.
    std::string decoded;
    if(bytes.size()>=3&&bytes.substr(0,3)=="\xEF\xBB\xBF")bytes.remove_prefix(3);
    else if(bytes.size()>=2&&(bytes.substr(0,2)=="\xFF\xFE"||bytes.substr(0,2)=="\xFE\xFF")){
        bool le=static_cast<unsigned char>(bytes[0])==0xFF;
        for(std::size_t i=2;i+1<bytes.size();i+=2){
            unsigned lo=static_cast<unsigned char>(bytes[i+(le?0:1)]);
            unsigned hi=static_cast<unsigned char>(bytes[i+(le?1:0)]);
            decoded+=hi==0&&lo<128?static_cast<char>(lo):'?';
        }
        bytes=decoded;
    }
    ParseResult result;
    enum class Section { other, hotkeys, hud };
    Section active=Section::other;
    while(!bytes.empty()){
        const auto pos=bytes.find('\n');
        auto line=trim(bytes.substr(0,pos));
        if(pos==std::string_view::npos)bytes={};else bytes.remove_prefix(pos+1);
        const auto comment=line.find_first_of(";#");
        line=trim(line.substr(0,comment));
        if(line.empty())continue;
        if(line.front()=='['){
            active=Section::other;
            if(line.size()>=2&&line.back()==']'){
                const auto section=upper(trim(line.substr(1,line.size()-2)));
                if(section=="HOTKEYS"){active=Section::hotkeys;result.foundSection=true;}
                else if(section=="HUD")active=Section::hud;
            }
            continue;
        }
        if(active==Section::other)continue;
        const auto eq=line.find('=');
        if(eq==std::string_view::npos)continue;
        auto name=upper(trim(line.substr(0,eq)));
        if(active==Section::hud){
            if(name=="POSITION"){
                const auto value=upper(trim(line.substr(eq+1)));
                result.foundPosition=true;
                result.invalidPosition=value!="TOPLEFT"&&value!="TOPRIGHT";
                result.position=value=="TOPRIGHT"?HudPosition::topRight:HudPosition::topLeft;
            }else if(name=="SCALEPERCENT"){
                auto value=trim(line.substr(eq+1));int n=0;bool valid=!value.empty()&&value.size()<=3;
                for(char c:value){if(c<'0'||c>'9'){valid=false;break;}n=n*10+c-'0';}
                result.scale=valid&&n>=80&&n<=150?n:100;
            }
            continue;
        }
        int key=parse_key(line.substr(eq+1));
        if(name=="TOGGLEHINTS"){
            result.invalidHints=key==0;result.keys.hints=key?key:Keys{}.hints;
        }else if(name=="TOGGLEHUD"){
            result.invalidHud=key==0;result.keys.hud=key?key:Keys{}.hud;
        }else if(name=="PAGEPREVIOUS")result.keys.previous=key?key:Keys{}.previous;
        else if(name=="PAGENEXT")result.keys.next=key?key:Keys{}.next;
    }
    // Never let one key toggle both views, including after an invalid value.
    if(result.keys.hints==result.keys.hud){result.conflict=true;result.keys={};}
    // Retain legacy F9/F10 assignments, even if they used page keys.
    auto& k=result.keys;
    auto free_key=[&](int chosen,int other){
        for(int p:{chosen,0x21,0x22,0x76,0x77,0x74,0x75})
            if(p!=k.hints&&p!=k.hud&&p!=other)return p;
        return 0x23;
    };
    k.previous=free_key(k.previous,k.next);
    k.next=free_key(k.next,k.previous);
    return result;
}
inline bool pressed(bool& held,bool down,bool foreground){
    const bool trigger=down&&!held&&foreground;
    held=down;
    return trigger;
}
inline std::string help(const Keys& keys){
    return label(keys.hints)+METRO_TEXT(" Hinweise  |  "," Hints  |  ")+label(keys.hud)+" HUD";
}
}
