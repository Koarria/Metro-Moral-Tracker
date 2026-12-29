#include "hud_m03.h"
#include "tasks.h"
#include <algorithm>
#include <cmath>
namespace {
ImU32 rgb(int r,int g,int b,bool hdr,int a=255){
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
std::string pts(const std::vector<int>& values){
    std::string s;for(int n:values){if(!s.empty())s+=" / ";if(n>0)s+="+";s+=std::to_string(n);}return s.empty()?"-":s;
}
struct Palette {
    ImU32 bg,card,line,ink,muted,green,amber,red;
    explicit Palette(bool hdr):bg(rgb(13,17,17,hdr,hdr?255:249)),card(rgb(30,39,37,hdr)),
        line(rgb(86,100,92,hdr)),ink(rgb(246,249,245,hdr)),muted(rgb(205,216,208,hdr)),
        green(rgb(177,229,148,hdr)),amber(rgb(255,210,127,hdr)),red(rgb(255,153,141,hdr)){}
};
struct Draw {
    ImDrawList* dl;ImFont* normal;ImFont* bold;float x,y,s;Palette c;
    ImVec2 p(float xx,float yy)const{return {std::round(x+xx*s),std::round(y+yy*s)};}
    float height(const std::string& str,float size,float wrap,bool strong=false)const{
        return (strong?bold:normal)->CalcTextSizeA(size*s,1e9f,wrap*s,str.c_str()).y/s;
    }
    float width(const std::string& str,float size,bool strong=false)const{
        return (strong?bold:normal)->CalcTextSizeA(size*s,1e9f,0,str.c_str()).x/s;
    }
    void text(float xx,float yy,float size,ImU32 color,const std::string& str,bool strong=false,float wrap=0)const{
        dl->AddText(strong?bold:normal,size*s,p(xx,yy),color,str.c_str(),nullptr,wrap*s);
    }
    void right(float right,float yy,float size,ImU32 color,const std::string& str,bool strong=false)const{
        text(right-width(str,size,strong),yy,size,color,str,strong);
    }
    void fill(float x1,float y1,float x2,float y2,ImU32 col,float rounding=4)const{dl->AddRectFilled(p(x1,y1),p(x2,y2),col,rounding*s);}
    void box(float w,float h)const{
        fill(0,0,w,h,c.bg,5);dl->AddRect(p(0,0),p(w,h),c.line,5*s,0,1.1f*s);
    }
};
}
void hud_draw_m03(const tracker::View& v,const hotkeys::Settings& settings,const hud::Hints& hints,float width,float height,bool hdr,ImFont* normal,ImFont* bold){
    using tracker::State;using tracker::Mark;
    if(!normal)normal=ImGui::GetFont();
    if(!bold)bold=normal;
    const bool ready=v.state==State::ready;
    const auto& catalog=tracker::tasks_for(v.level);
    const bool show=ready&&v.score_ready&&hints.visible&&!catalog.empty();
    constexpr float w=440,panel=650,gap=12,margin=16;
    float scale=std::min({std::clamp(height/1080.f,.45f,2.5f)*float(settings.scale)/100.f,
        width/(w+2*margin+(show?panel+gap:0)),height/(show?880.f:440.f)});
    const float x=settings.position==hotkeys::HudPosition::topRight?width-(w+margin)*scale:margin*scale,y=margin*scale;
    const Palette c(hdr);Draw d{ImGui::GetForegroundDrawList(),normal,bold,x,y,scale,c};
    if(!ready){
        d.box(w,110);d.fill(10,10,14,34,c.amber,1);
        d.text(24,12,20,c.ink,"METRO EXODUS · MORAL TRACKER",true);
        d.text(16,49,18,c.muted,v.state==State::incompatible?"Spielversion nicht unterstützt":
            v.state==State::other_map?"Für dieses Kapitel nicht verfügbar":"Warte auf Spielstand ...");
        d.text(16,82,16,c.muted,hotkeys::label(settings.keys.hud)+" HUD");
        return;
    }
    const float card_end=v.threshold?190.f:137.f;
    float base=card_end+12;
    const float forecast_h=std::max(18.f,d.height(v.forecast,18,w-32));
    const float companions_y=base+64+forecast_h+8;
    const auto footer=(!catalog.empty()?hotkeys::label(settings.keys.hints)+" Hinweise  |  ":"")+hotkeys::label(settings.keys.hud)+" HUD";
    const float h=companions_y+3*25+12+std::max(18.f,d.height(footer,16,w-32))+9;
    d.box(w,h);
    d.fill(10,10,14,35,c.amber,1);
    d.text(24,11,20,c.ink,v.chapter,true);
    d.right(w-15,15,14,c.muted,"MORALPUNKTE",true);
    d.fill(10,44,w-10,card_end,c.card);
    if(v.score_ready){
        std::string score=std::to_string(v.score);
        auto col=v.threshold?(v.impossible?c.red:v.score>=v.threshold?(v.estimated?c.amber:c.green):c.amber):c.ink;
        float score_size=44;
        if(d.width(score,score_size,true)>220)score_size=32;
        d.text(20,50,score_size,col,score,true);
        const auto sw=d.width(score,score_size,true);
        d.text(26+sw,70,23,c.muted,v.threshold?(v.estimated?"/ ca. ":"/ ")+std::to_string(v.threshold):"",true);
        d.text(20,105,18,c.ink,"+"+std::to_string(v.earned)+" erhalten");
        d.right(w-20,105,18,c.muted,"-"+std::to_string(v.lost)+" verloren");
        if(v.threshold){
            const auto bar=v.impossible?c.red:v.score>=v.threshold&&!v.estimated?c.green:c.amber;
            float fraction=std::clamp(float(v.score)/float(v.threshold),0.f,1.f);
            d.fill(20,133,w-20,141,c.line,3);
            if(fraction>0)d.fill(20,133,20+(w-40)*fraction,141,bar,3);
            d.text(20,153,17,bar,v.goal,true,w-40);
        }else d.right(w-20,72,16,c.muted,"Letzter Gebietsstand");
    }else d.text(20,77,19,c.muted,"Warte auf aktuellen Punktestand ...",true,w-40);
    d.text(16,base,16,c.muted,"BEGLEITER · MINDESTENS 2 NÖTIG",true);
    d.text(16,base+23,34,v.forecast_valid?(v.forecast_good?c.green:v.forecast_bad?c.amber:c.ink):c.muted,
        v.forecast_valid?std::to_string(v.positive)+" / 3":"- / 3",true);
    d.text(16,base+64,18,v.forecast_good?c.green:v.forecast_bad?c.amber:c.muted,v.forecast,false,w-32);
    const char* names[]={"Duke · Wolga","Damir · Kaspische Wüste","Aljoscha · Taiga"};
    for(unsigned i=0;i<3;++i){
        auto state=v.forecast_valid?v.companions[i]:tracker::Companion::unknown;
        d.text(16,companions_y+25*float(i),17,c.ink,names[i]);
        d.right(w-16,companions_y+25*float(i),17,state==tracker::Companion::positive?c.green:state==tracker::Companion::missing?c.amber:c.muted,status(state),true);
    }
    d.text(16,companions_y+87,16,c.muted,footer,false,w-32);
    if(!show)return;

    const int page=std::clamp(hints.page,0,hud::pages(catalog.size())-1);
    const auto first=std::size_t(page*hud::per_page),end=std::min(catalog.size(),first+hud::per_page);
    auto panelx=settings.position==hotkeys::HudPosition::topRight?x-(panel+gap)*scale:x+(w+gap)*scale;
    Draw t{d.dl,normal,bold,panelx,y,scale,c};
    struct Row{std::string title,point,caption,note;ImU32 color,point_color;float title_h,caption_h,note_h,total;};
    std::vector<Row> rows;
    constexpr float label_width=panel-152;
    float row_y=92;
    std::string summary=v.tasks.valid?"Grün: erledigt · Gelb: vermutlich / unklar · Rot: Abzug":"Aufgabenstatus noch nicht sicher erkennbar";
    // Always retain descriptions, even if no graph is loaded.
    int unattributed=v.tasks.valid?v.tasks.unattributed_loss:v.lost;
    std::string warning=unattributed>0?"Nicht zugeordnete Abzüge: -"+std::to_string(unattributed):"Markierungen können fehlen. Der Punktestand bleibt korrekt.";
    float summary_h=t.height(summary,16,panel-32);
    float warning_h=t.height(warning,16,panel-32);
    row_y=53+summary_h+warning_h+16;
    for(std::size_t i=first;i<end;++i){
        const auto& task=catalog[i];
        auto it=v.tasks.marks.find(task.key);tracker::TaskStatus mark;
        if(it!=v.tasks.marks.end())mark=it->second;
        Row r;r.title=std::string(task.label)+(task.approximate?" *":"");r.point=pts(task.points);r.note=task.note;
        r.color=c.ink;r.point_color=task.points.empty()?c.muted:task.points[0]<0?c.red:c.green;
        switch(mark.mark){
        case Mark::done:r.color=c.green;r.caption="ERLEDIGT";r.point=pts(mark.points);break;
        case Mark::likely:r.color=c.amber;r.caption=mark.points.size()>1?"VERMUTLICH ERLEDIGT · Bonus unklar":"VERMUTLICH ERLEDIGT";r.point=pts(mark.points);break;
        case Mark::deduction:case Mark::likely_deduction:
            r.color=c.red;r.caption=mark.mark==Mark::deduction?"ABZUG":"ABZUG VERMUTLICH";
            r.point=(mark.lower_bound?"mind. ":"")+pts(mark.points);
            if(mark.count>1)r.caption+=" ("+std::to_string(mark.count)+"x)";
            break;
        case Mark::failed:r.color=c.amber;r.caption="BONUS MÖGLICHERWEISE VERPASST";r.point="kein Abzug";r.point_color=c.amber;break;
        case Mark::unclear:r.color=c.amber;r.caption="ERGEBNIS UNKLAR";break;
        default:break;
        }
        r.title_h=t.height(r.title,19,label_width,true);
        r.caption_h=r.caption.empty()?0:t.height(r.caption,15,panel-32,true)+4;
        r.note_h=t.height(r.note,17,panel-36);
        r.total=12+r.title_h+5+r.caption_h+r.note_h+12;
        rows.push_back(std::move(r));
    }
    float panel_h=row_y+35;
    for(auto& row:rows)panel_h+=row.total+6;
    // At 1080p the longest four consecutive descriptions fit; smaller
    // windows or user scaling increase the available logical fit as necessary.
    if(panel_h*scale>height-2*margin*scale){
        const float smaller=height/(panel_h+2*margin);
        // Keep main HUD aligned while shrinking only the optional panel.
        t.s=smaller;
        t.x=settings.position==hotkeys::HudPosition::topRight?x-gap*scale-panel*smaller:x+(w+gap)*scale;
    }
    t.box(panel,panel_h);
    t.text(16,11,22,c.ink,"Moralaufgaben",true);
    t.right(panel-16,15,17,c.muted,std::to_string(page+1)+" / "+std::to_string(hud::pages(catalog.size())),true);
    t.text(16,53,16,c.muted,summary,false,panel-32);
    t.text(16,55+summary_h,16,unattributed>0?c.amber:c.muted,warning,false,panel-32);
    for(auto& row:rows){
        t.fill(9,row_y,panel-9,row_y+row.total,c.card,4);
        t.text(17,row_y+10,19,row.color,row.title,true,label_width);
        t.right(panel-18,row_y+10,18,row.point_color,row.point,true);
        float yy=row_y+10+row.title_h+5;
        if(!row.caption.empty()){t.text(17,yy,15,row.color,row.caption,true,panel-32);yy+=row.caption_h;}
        t.text(17,yy,17,c.ink,row.note,false,panel-36);
        row_y+=row.total+6;
    }
    t.text(16,panel_h-25,16,c.muted,hotkeys::label(settings.keys.previous)+" / "+hotkeys::label(settings.keys.next)+" Seiten  |  * Details noch nicht vollständig bestätigt",false,panel-32);
}
