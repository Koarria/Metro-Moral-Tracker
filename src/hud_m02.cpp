#include "hud_m02.h"
#include <algorithm>
namespace {
ImU32 rgb(int r,int g,int b,bool hdr,int a=255){
    // Use M01 conservative brightness for PQ; SDR retains Last Light palette.
    if(hdr){r=r*62/100;g=g*62/100;b=b*62/100;}
    return IM_COL32(r,g,b,a);
}
std::string status(tracker::Companion c){
    switch(c){
    case tracker::Companion::positive:return "Guter Ausgang";
    case tracker::Companion::active:return "In Arbeit";
    case tracker::Companion::pending:return "Noch offen";
    case tracker::Companion::missing:return "Nicht bestätigt";
    case tracker::Companion::conflict:return "Unklar";
    default:return "Unbekannt";
    }
}
}
void hud_draw_m02(const tracker::View& v,const hotkeys::Settings& settings,bool details,float width,float height,bool hdr,ImFont* normal,ImFont* bold){
    using tracker::State;
    if(!normal)normal=ImGui::GetFont();if(!bold)bold=normal;
    const bool ready=v.state==State::ready;
    const bool show=ready&&details;
    const float h=ready?(v.threshold?268.f:226.f)+(show?80.f:0.f):94.f,w=360.f;
    float scale=std::min({std::clamp(height/1080.f,.55f,2.5f),width/(w+28),height/(h+28)});
    const float x=settings.position==hotkeys::HudPosition::topRight?width-(w+16)*scale:16*scale,y=16*scale;
    auto p=[&](float xx,float yy){return ImVec2(x+xx*scale,y+yy*scale);};
    auto color=[&](int r,int g,int b,int a=255){return rgb(r,g,b,hdr,a);};
    auto ink=color(237,241,234),muted=color(168,181,173),green=color(164,211,137),amber=color(232,190,115),red=color(237,137,125);
    auto* dl=ImGui::GetForegroundDrawList();
    dl->AddRectFilled(p(0,0),p(w,h),color(15,18,18,hdr?255:234),5*scale);
    dl->AddRect(p(0,0),p(w,h),color(106,116,109,155),5*scale,0,scale);
    dl->AddRectFilled(p(9,8),p(12,30),amber,1*scale);
    dl->PushClipRect(p(4,4),p(w-4,h-4),true);
    auto text=[&](float xx,float yy,float size,ImU32 c,const std::string& str,bool strong=false,float wrap=0){
        dl->AddText(strong?bold:normal,size*scale,p(xx,yy),c,str.c_str(),nullptr,wrap*scale);
    };
    auto right=[&](float yy,float size,ImU32 c,const std::string& str){
        auto tw=normal->CalcTextSizeA(size*scale,1e9f,0,str.c_str()).x/scale;
        text(w-15-tw,yy,size,c,str);
    };
    if(!ready){
        text(20,10,16,ink,"METRO EXODUS  ·  MORAL TRACKER",true);
        text(15,38,16,muted,v.state==State::incompatible?"Spielversion nicht unterstützt":
            v.state==State::other_map?"Für dieses Kapitel nicht verfügbar":"Warte auf Spielstand ...");
        text(15,h-24,12,muted,hotkeys::label(settings.keys.hud)+" HUD");
        dl->PopClipRect();return;
    }
    text(20,10,16,ink,v.chapter,true);
    right(12,12,muted,"MORALPUNKTE");
    dl->AddRectFilled(p(10,38),p(w-10,v.threshold?152:111),color(31,39,37),3*scale);
    if(v.score_ready){
        auto score=std::to_string(v.score);
        ImU32 scoreColor=v.threshold?(v.impossible?red:v.score>=v.threshold?(v.estimated?amber:green):amber):ink;
        text(19,43,38,scoreColor,score,true);
        const auto sw=bold->CalcTextSizeA(38*scale,1e9f,0,score.c_str()).x/scale;
        if(v.threshold)text(24+sw,61,23,muted,(v.estimated?"/ ca. ":"/ ")+std::to_string(v.threshold));
        else text(24+sw,63,14,muted,"Letzter Gebietsstand");
        text(19,89,14,ink,"+"+std::to_string(v.earned)+" erhalten");
        right(89,14,muted,"-"+std::to_string(v.lost)+" verloren");
        if(v.threshold){
            const auto barColor=v.impossible?red:v.score>=v.threshold&&!v.estimated?green:amber;
            float fraction=std::clamp(float(v.score)/float(v.threshold),0.f,1.f);
            dl->AddRectFilled(p(19,111),p(w-19,117),color(64,75,71),2*scale);
            if(fraction>0)dl->AddRectFilled(p(19,111),p(19+(w-38)*fraction,117),barColor,2*scale);
            text(19,125,13,barColor,v.goal,true,w-38);
        }
    }else text(19,54,16,muted,"Warte auf aktuellen Punktestand ...",false,w-38);
    float base=v.threshold?163.f:121.f;
    text(15,base,12,muted,"BEGLEITER  ·  MINDESTENS 2 NÖTIG",true);
    if(v.forecast_valid)text(15,base+17,28,v.forecast_good?green:v.forecast_bad?amber:ink,std::to_string(v.positive)+" / 3",true);
    else text(15,base+17,28,muted,"- / 3",true);
    text(15,base+48,13,v.forecast_good?green:v.forecast_bad?amber:muted,v.forecast,false,w-30);
    if(show){
        float yy=base+76;
        const char* names[]={"Duke · Wolga","Damir · Kaspische Wüste","Aljoscha · Taiga"};
        for(unsigned i=0;i<3;++i){
            auto c=v.forecast_valid?v.companions[i]:tracker::Companion::unknown;
            text(15,yy,13,ink,names[i]);
            right(yy,13,c==tracker::Companion::positive?green:c==tracker::Companion::missing?amber:muted,status(c));yy+=21;
        }
    }
    // Footer has its own row; long configured key labels wrap if necessary.
    text(15,h-18,11,muted,hotkeys::label(settings.keys.hints)+" Begleiter  |  "+hotkeys::label(settings.keys.hud)+" HUD");
    dl->PopClipRect();
}
