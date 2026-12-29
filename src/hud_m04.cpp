#include "hud_m04.h"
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
// Lay out the two complete lists at the widest useful widths before reducing
// text size. Cache the measured rows until game state or viewport changes.
enum class Role {ink,muted,green,amber,red};
ImU32 tone(const Palette& c,Role role){
    switch(role){
    case Role::muted:return c.muted;
    case Role::green:return c.green;
    case Role::amber:return c.amber;
    case Role::red:return c.red;
    default:return c.ink;
    }
}
constexpr float body=17,title_size=18,small=15,pad=12,row_gap=3;
struct Row {
    std::string title,point,note;
    Role role=Role::ink,point_role=Role::muted;
    float title_width=0,title_h=0,note_h=0,total=0;
};
struct Panel {
    std::vector<Row> rows;
    std::string heading,summary,footer;
    Role accent=Role::green,summary_role=Role::muted;
    float width=0,header_h=0,footer_h=0,height=0;
};
struct Layout {
    Panel positive,negative;
    float scale=1;
    bool fits=false;
};
Row row_for(const tracker::Task& task,const tracker::TaskResult& result){
    using tracker::Mark;
    Row r;
    r.title=std::string(task.label)+(task.approximate?" *":"");
    r.point=task.points.empty()?"Tipp":pts(task.points);
    r.note=task.note;
    r.point_role=task.points.empty()?Role::muted:task.points[0]<0?Role::red:Role::green;
    if(!result.valid)return r;
    auto it=result.marks.find(task.key);if(it==result.marks.end())return r;
    const auto& m=it->second;
    switch(m.mark){
    case Mark::done:r.role=Role::green;r.title+=" · Erledigt";r.point=pts(m.points);break;
    case Mark::likely:r.role=Role::amber;r.title+=m.points.size()>1?" · Vermutlich erledigt (Bonus unklar)":" · Vermutlich erledigt";r.point=pts(m.points);break;
    case Mark::deduction:case Mark::likely_deduction:
        r.role=Role::red;r.title+=m.mark==Mark::deduction?" · Abzug":" · Abzug vermutlich";
        r.point=(m.lower_bound?"mind. ":"")+pts(m.points);
        if(m.count>1)r.title+=" ("+std::to_string(m.count)+"x)";
        break;
    case Mark::failed:r.role=Role::amber;r.title+=" · Bonus möglicherweise verpasst";r.point="kein Abzug";r.point_role=Role::amber;break;
    case Mark::unclear:r.role=Role::amber;r.title+=" · Ergebnis unklar";break;
    default:break;
    }
    return r;
}
Layout lists(const tracker::View& v,const std::vector<tracker::Task>& catalog){
    Layout l;
    l.positive.heading="Punkte & Empfehlungen";
    l.positive.summary=v.tasks.valid?"Grün: erledigt · Gelb: vermutlich / unklar":"Aufgabenstatus noch nicht sicher erkennbar";
    l.positive.footer="* Details nicht vollständig bestätigt. Markierungen können fehlen.";
    l.negative.heading="Punkteabzüge vermeiden";
    l.negative.accent=Role::red;
    const int loss=v.tasks.valid?v.tasks.unattributed_loss:v.lost;
    l.negative.summary=loss>0?"Nicht zugeordnete Abzüge: -"+std::to_string(loss):"Rot markiert: erkannter oder vermuteter Abzug";
    if(loss>0)l.negative.summary_role=Role::amber;
    l.negative.footer="Der Punktestand bleibt unabhängig von den Markierungen.";
    for(const auto& task:catalog){
        const bool negative=!task.points.empty()&&task.points[0]<0;
        (negative?l.negative.rows:l.positive.rows).push_back(row_for(task,v.tasks));
    }
    return l;
}
void measure(Panel& p,const Draw& d,float width){
    p.width=width;
    // The title can wrap in narrow windows; the count is right-aligned.
    p.header_h=9+std::max(21.f,d.height(p.heading,20,width-75,true))+5+
        d.height(p.summary,small,width-2*pad)+9;
    p.footer_h=d.height(p.footer,small,width-2*pad)+14;
    p.height=p.header_h+p.footer_h;
    for(auto& row:p.rows){
        float point_width=d.width(row.point,title_size,true);
        row.title_width=std::max(65.f,width-2*pad-point_width-10);
        row.title_h=std::max(title_size,d.height(row.title,title_size,row.title_width,true));
        row.note_h=d.height(row.note,body,width-2*pad);
        row.total=7+row.title_h+3+row.note_h+7;
        p.height+=row.total+row_gap;
    }
    if(p.rows.empty())p.height+=body+14;
}
Layout fit_layout(const Layout& base,Draw d,float available_w,float available_h,float target){
    Layout answer=base;
    float s=std::min(target,available_w/700.f);
    // Each pass uses all available horizontal space. Only reduce the text
    // if neither width allocation can fit both complete lists vertically.
    for(int attempt=0;attempt<48;++attempt){
        d.s=s;
        const float total=available_w/s;
        const float min_w=std::min(350.f,total*.48f);
        const float max_w=total-min_w;
        float best=1e9f;
        Layout candidate=base;candidate.scale=s;
        for(int i=0;i<=16;++i){
            const float p=min_w+(max_w-min_w)*float(i)/16.f;
            measure(candidate.positive,d,p);
            measure(candidate.negative,d,total-p);
            const float tallest=std::max(candidate.positive.height,candidate.negative.height);
            if(tallest<best){
                best=tallest;answer=candidate;
            }
        }
        // Keep 2 physical px spare for the rounded edge/stroke.
        if(best*s<=available_h-2){answer.fits=true;return answer;}
        s*=.95f;
    }
    return answer;
}
struct Cache {
    std::string level;
    bool valid=false,initialized=false;
    int loss=0;
    float width=0,height=0,target=0;
    ImFont* normal=nullptr;ImFont* bold=nullptr;
    std::map<std::string,tracker::TaskStatus> marks;
    Layout layout;
    const Layout& get(const tracker::View& v,const std::vector<tracker::Task>& tasks,const Draw& d,float w,float h,float s){
        int n=v.tasks.valid?v.tasks.unattributed_loss:v.lost;
        if(!initialized||v.level!=level||valid!=v.tasks.valid||loss!=n||width!=w||height!=h||target!=s||
            normal!=d.normal||bold!=d.bold||marks!=v.tasks.marks){
            level=v.level;valid=v.tasks.valid;loss=n;width=w;height=h;target=s;
            normal=d.normal;bold=d.bold;marks=v.tasks.marks;
            layout=fit_layout(lists(v,tasks),d,w,h,s);initialized=true;
        }
        return layout;
    }
};
void draw_panel(const Draw& d,const Panel& p){
    d.box(p.width,p.height);
    const auto& c=d.c;
    d.fill(8,9,11,30,tone(c,p.accent),1);
    d.text(16,10,20,c.ink,p.heading,true,p.width-75);
    d.right(p.width-pad,12,16,c.muted,std::to_string(p.rows.size()),true);
    d.text(pad,14+std::max(21.f,d.height(p.heading,20,p.width-75,true)),small,tone(c,p.summary_role),p.summary,false,p.width-2*pad);
    float y=p.header_h;
    for(const auto& row:p.rows){
        d.fill(5,y,p.width-5,y+row.total,c.card,3);
        d.text(pad,y+7,title_size,tone(c,row.role),row.title,true,row.title_width);
        d.right(p.width-pad,y+7,title_size,tone(c,row.point_role),row.point,true);
        d.text(pad,y+7+row.title_h+3,body,c.ink,row.note,false,p.width-2*pad);
        y+=row.total+row_gap;
    }
    if(p.rows.empty()){d.text(pad,y+3,body,c.muted,"Keine Einträge");y+=body+14;}
    d.text(pad,y+5,small,c.muted,p.footer,false,p.width-2*pad);
}
}
hud::LayoutReport hud_draw_m04(const tracker::View& v,const hotkeys::Settings& settings,const hud::Hints& hints,float width,float height,bool hdr,ImFont* normal,ImFont* bold){
    using tracker::State;
    if(!normal)normal=ImGui::GetFont();
    if(!bold)bold=normal;
    const bool ready=v.state==State::ready;
    const auto& catalog=tracker::tasks_for(v.level);
    const bool show=ready&&v.score_ready&&hints.visible&&!catalog.empty();
    constexpr float w=440,gap=12,margin=16;
    float scale=std::min({std::clamp(height/1080.f,.45f,2.5f)*float(settings.scale)/100.f,
        width/(w+2*margin+(show?700+2*gap:0)),height/440.f});
    const float x=settings.position==hotkeys::HudPosition::topRight?width-(w+margin)*scale:margin*scale,y=margin*scale;
    const Palette c(hdr);Draw d{ImGui::GetForegroundDrawList(),normal,bold,x,y,scale,c};
    if(!ready){
        d.box(w,110);d.fill(10,10,14,34,c.amber,1);
        d.text(24,12,20,c.ink,"METRO EXODUS · MORAL TRACKER",true);
        d.text(16,49,18,c.muted,v.state==State::incompatible?"Spielversion nicht unterstützt":
            v.state==State::other_map?"Für dieses Kapitel nicht verfügbar":"Warte auf Spielstand ...");
        d.text(16,82,16,c.muted,hotkeys::label(settings.keys.hud)+" HUD");
        return {};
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
    if(!show)return {};

    // Three separate panels: the unchanged tracker, all positive/neutral
    // events, all negative events. Mirrored when the HUD is on the right.
    const float available_w=width-(w+2*margin+2*gap)*scale;
    const float available_h=height-2*margin*scale;
    static auto* cache=new Cache;
    const auto& layout=cache->get(v,catalog,d,available_w,available_h,scale);
    const float hint_s=layout.scale,positive_w=layout.positive.width*hint_s,negative_w=layout.negative.width*hint_s;
    const bool right=settings.position==hotkeys::HudPosition::topRight;
    const float positive_x=right?x-gap*scale-positive_w:x+(w+gap)*scale;
    const float negative_x=right?positive_x-gap*scale-negative_w:positive_x+positive_w+gap*scale;
    Draw positive{d.dl,normal,bold,positive_x,y,hint_s,c};
    Draw negative{d.dl,normal,bold,negative_x,y,hint_s,c};
    draw_panel(positive,layout.positive);
    draw_panel(negative,layout.negative);
    return {static_cast<unsigned>(layout.positive.rows.size()),static_cast<unsigned>(layout.negative.rows.size()),
        body*hint_s,layout.fits};
}
