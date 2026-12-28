#include "hud.h"
#include "hud_layout.h"
#include "forecast.h"
#include "imgui.h"
#include <cfloat>
#include <cstdio>
#include <utility>
#include <cstring>

void hud_load_fonts(ImFont*& regular,ImFont*& bold);
namespace {
ImFont* regular=nullptr;
ImFont* bold=nullptr;
constexpr ImU32 bg=IM_COL32(15,18,18,234), edge=IM_COL32(106,116,109,155);
constexpr ImU32 ink=IM_COL32(237,241,234,255), muted=IM_COL32(168,181,173,255);
constexpr ImU32 green=IM_COL32(164,211,137,255), amber=IM_COL32(232,190,115,255);
constexpr ImU32 red=IM_COL32(237,137,125,255), card=IM_COL32(31,39,37,240);
constexpr ImU32 track=IM_COL32(59,68,64,255);
hotkeys::HudPosition hudPosition=hotkeys::HudPosition::topLeft;
std::string normalHelp=hotkeys::help({});
std::string overflowHelp=normalHelp+METRO_TEXT("  |  Strg + Pfeil hoch/runter: Liste scrollen","  |  Ctrl + Up/Down: Scroll list");
struct Row {std::string label,hint,qual; ImU32 color=ink;};
struct Model {
    bool valid=false;
    std::string chapter, status, score, threshold, forecastStatus, forecastNumbers, forecastExtra, detail, change, taskSummary,note;
    ImU32 forecastColor=muted;
    std::vector<Row> rows;
    TrackerView prev;
    bool initialized=false, showHints=false, renderHints=false;
    float w=0,h=0,margin=0,offset=0;
    hudlayout::Plan plan;
};
Model m;

void label(ImDrawList* dl, ImFont* font,float size,float x,float y,ImU32 color,
           const std::string& str,float wrap=0){
    if(!str.empty())dl->AddText(font,size,ImVec2(x,y),color,str.c_str(),nullptr,wrap);
}
ImVec2 extent(ImFont* font,float size,const std::string& str,float width){
    if(str.empty())return ImVec2(0,0);
    return font->CalcTextSizeA(size,FLT_MAX,(std::max)(1.f,width),str.c_str());
}
float block(ImFont* font,float size, const std::string& str,float width,
            ImDrawList* dl=nullptr,float x=0,float y=0,ImU32 color=ink){
    float h=extent(font,size,str,width).y;
    if(dl)label(dl,font,size,x,y,color,str,width);
    return h;
}
void rect(ImDrawList* dl,float x,float y,float w,float h,ImU32 color,float rounding=0){
    if(w>0&&h>0)dl->AddRectFilled(ImVec2(x,y),ImVec2(x+w,y+h),color,rounding);
}
std::string state(const std::string& s){
    if(s=="Unsupported EXE or hash read failed")return METRO_TEXT("Spielversion nicht unterstützt / Hash nicht lesbar","Unsupported game version / cannot read hash");
    if(s=="Tracker worker stopped (exception)")return METRO_TEXT("Tracker wurde wegen eines Fehlers gestoppt","Tracker stopped due to an error");
    if(s=="Confirming campaign data")return METRO_TEXT("Spielstand wird bestätigt ...","Confirming campaign data ...");
    if(s=="Waiting for level code")return METRO_TEXT("Spielversion wird geprüft ...","Checking game version ...");
    return METRO_TEXT("Warte auf lesbare Kampagnendaten ...","Waiting for campaign data ...");
}
bool same(const TrackerView& a,const TrackerView& b){
    return a.valid==b.valid&&a.total==b.total&&a.positive==b.positive&&
        a.negative==b.negative&&a.chapter==b.chapter&&a.status==b.status&&
        a.change==b.change&&a.records==b.records;
}
void make_forecast(const TrackerView& v){
    using namespace moralforecast;
    m.forecastStatus.clear();m.forecastNumbers.clear();m.forecastExtra.clear();
    m.forecastColor=muted;
    if(!v.valid)return;
    const auto p=forecast(v.records,v.chapter);
    if(!p.known() || p.total!=v.total){
        m.forecastStatus=METRO_TEXT("Gutes Ende: Prognose unbekannt","Good ending: Forecast unavailable");
        m.forecastColor=amber;
        if(p.total!=v.total)m.forecastNumbers=METRO_TEXT("Punktedaten stimmen nicht überein","Moral point data does not match");
        else if(p.reason==Reason::unmatched)m.forecastNumbers=METRO_TEXT("Unbekannte oder zusätzliche Ereignisse: ","Unknown or extra events: ")+std::to_string(p.unmatched);
        else if(p.reason==Reason::futureRecords)m.forecastNumbers=METRO_TEXT("Kapitel und Ereignisliste widersprechen sich","Chapter and event list are inconsistent");
        else m.forecastNumbers=METRO_TEXT("Kapitel nicht im Hauptspielkatalog","Chapter not in main campaign catalog");
        return;
    }
    if(p.status==Status::reached){
        m.forecastStatus=METRO_TEXT("Gutes Ende: Schwelle erreicht","Good ending: Threshold reached");
        m.forecastColor=green;
    }else if(p.status==Status::possible){
        m.forecastStatus=METRO_TEXT("Gutes Ende: theoretisch möglich","Good ending: Theoretically possible");
        m.forecastColor=amber;
    }else{
        m.forecastStatus=METRO_TEXT("Gutes Ende: laut Katalog nicht erreichbar","Good ending: Unreachable according to catalog");
        m.forecastColor=red;
    }
    // Preserve the existing threshold line; add remaining opportunities and bound.
    m.forecastNumbers=METRO_TEXT("Max. offene Pluspunkte: ","Max. remaining positive points: ")+std::to_string(p.remaining);
    m.forecastNumbers+=METRO_TEXT("\nObergrenze: ","\nUpper bound: ")+std::to_string(p.finalUpper);
    if(p.status==Status::possible)
        m.forecastNumbers+="  |  "+std::to_string(p.requiredPercent)+METRO_TEXT("% der Restpunkte nötig","% of remaining points needed");
    else if(p.status==Status::insufficient)
        m.forecastNumbers+=METRO_TEXT("  |  Selbst dann fehlen ","  |  Still short by ")+std::to_string(threshold-p.finalUpper);
    m.forecastExtra="Max. +"+std::to_string(p.currentRemaining)+METRO_TEXT(" hier  |  +"," here  |  +")+std::to_string(p.futureRemaining)+METRO_TEXT(" später"," later");
    m.forecastExtra+=METRO_TEXT(". Verpasste Gelegenheiten im laufenden Kapitel können enthalten sein.",". May include missed opportunities in this chapter.");
}
void make_model(const TrackerView& v){
    m.valid=v.valid;m.chapter=v.chapter;m.status=state(v.status);
    m.score=std::to_string(v.total)+" / 110";
    m.threshold=v.total>=110?(METRO_TEXT("Schwelle erreicht  |  ","Threshold reached  |  ")+std::to_string(v.total-110)+METRO_TEXT(" Reserve"," spare")):
        (METRO_TEXT("Noch ","Need ")+std::to_string(110-v.total)+METRO_TEXT(" bis zur Schwelle"," more to reach threshold"));
    m.detail="+"+std::to_string(v.positive)+METRO_TEXT(" erhalten   -"," gained   -")+std::to_string(v.negative)+METRO_TEXT(" verloren"," lost");
    m.change.clear();
    int n=0,delta=0;
    #ifdef _MSC_VER
    const int parsed=sscanf_s(v.change.c_str(),"New events: %d | net %d",&n,&delta);
#else
    const int parsed=std::sscanf(v.change.c_str(),"New events: %d | net %d",&n,&delta);
#endif
    if(parsed==2)
        m.change=METRO_TEXT("Neu: ","New: ")+std::to_string(n)+METRO_TEXT(" Ereignis"," event")+(n==1?"":METRO_TEXT("se","s"))+METRO_TEXT(" | Netto "," | Net ")+(delta>=0?"+":"")+std::to_string(delta);
    else if(v.change=="Save / event list changed")m.change=METRO_TEXT("Spielstand / Ereignisliste geändert","Save / event list changed");
    m.rows.clear();m.note.clear();m.taskSummary.clear();
    make_forecast(v);
    if(!v.valid)return;
    const auto p=progress(v.records,v.chapter);
    m.taskSummary=METRO_TEXT("Aufgaben: ","Objectives: ")+std::to_string(p.done)+"/"+std::to_string(p.max)+
        METRO_TEXT("  |  Pluspunkte: ","  |  Positive points: ")+std::to_string(p.points)+"/"+std::to_string(p.maximum)+
        METRO_TEXT("  |  Negative Ereignisse: ","  |  Negative events: ")+std::to_string(p.penalties);
    if(p.overflow)m.taskSummary+="  |  "+std::to_string(p.overflow)+METRO_TEXT(" zusätzliche Buchungen"," extra entries");
    for(const auto& t:tasks)if(v.chapter==t.chapter){
        Row r;const int a=actual(v.records,t),count=(std::min)(a,t.instances);
        const char* status=t.points>0?(count==t.instances?METRO_TEXT("Erledigt","Completed"):count?METRO_TEXT("Teilweise","Partial"):METRO_TEXT("Offen","Open")):(count?METRO_TEXT("Verlust","Lost"):METRO_TEXT("Vermeiden","Avoid"));
        r.color=t.points>0?(count==t.instances?green:amber):(count?red:muted);
        r.label=(t.points>0?"+":"")+std::to_string(t.points)+"  |  "+status+
            "  "+std::to_string(count)+"/"+std::to_string(t.instances);
        if(a>t.instances)r.label+=METRO_TEXT(" (Ist: "," (Actual: ")+std::to_string(a)+")";
        r.hint=t.hint;
        if(std::strcmp(t.confidence,"approx")==0)r.qual=METRO_TEXT("Zuordnung vorläufig","Provisional mapping");
        else if(std::strcmp(t.confidence,"id")==0)r.qual=METRO_TEXT("Auslöser nicht bestätigt","Trigger unconfirmed");
        m.rows.emplace_back(std::move(r));
    }
    for(const auto& n:notes)if(v.chapter==n.chapter)m.note=n.text;
}
// All layout heights use the same text metrics and wrapping as actual drawing.
// They also handle long strings and variable score widths.
float header(float f,float width,bool expanded,ImDrawList* dl=nullptr,float x=0,float y=0){
    const float top=y;
    y+=0.80f*f;
    const std::string name=METRO_TEXT("MORALPUNKTE","MORAL POINTS");
    const float left=extent(bold,f*0.86f,name,FLT_MAX).x;
    const float right=extent(regular,f*0.92f,m.chapter,FLT_MAX).x;
    if(m.valid&&left+right+f<=width){
        if(dl){label(dl,bold,f*0.86f,x,y,muted,name,width);label(dl,regular,f*0.92f,x+width-right,y,ink,m.chapter);}
        y+=1.2f*f;
    }else{
        y+=block(bold,f*0.86f,name,width,dl,x,y,muted)+0.28f*f;
        if(m.valid)y+=block(regular,f*0.92f,m.chapter,width,dl,x,y,ink)+0.25f*f;
    }
    if(!m.valid){
        y+=block(regular,f,m.status,width,dl,x,y,amber)+0.3f*f;
        return y-top;
    }
    y+=0.20f*f;
    const ImU32 scoreColor=m.prev.total>=110?green:ink;
    y+=block(bold,f*1.72f,m.score,width,dl,x,y,scoreColor)+0.28f*f;
    if(dl){
        rect(dl,x,y,width,0.32f*f,track,0.16f*f);
        const float q=std::clamp(m.prev.total/110.0f,0.0f,1.0f);
        rect(dl,x,y,width*q,0.32f*f,m.prev.total>=110?green:amber,0.16f*f);
    }
    y+=0.66f*f;
    y+=block(regular,f*0.94f,m.threshold,width,dl,x,y,m.prev.total>=moralforecast::threshold?green:amber)+0.30f*f;
    if(!m.forecastStatus.empty()){
        y+=block(bold,f*0.92f,m.forecastStatus,width,dl,x,y,m.forecastColor)+0.20f*f;
        y+=block(regular,f*0.87f,m.forecastNumbers,width,dl,x,y,muted)+0.25f*f;
        if(expanded&&!m.forecastExtra.empty())
            y+=block(regular,f*0.83f,m.forecastExtra,width,dl,x,y,muted)+0.28f*f;
    }
    y+=block(regular,f*0.87f,m.detail,width,dl,x,y,muted);
    if(!m.change.empty()){
        y+=0.24f*f;
        y+=block(regular,f*0.87f,m.change,width,dl,x,y,muted);
    }
    if(expanded){
        y+=0.66f*f;if(dl)rect(dl,x,y,width,1.f,edge);
        y+=0.52f*f;
        y+=block(bold,f*0.98f,m.taskSummary,width,dl,x,y,ink);
        y+=0.60f*f;
    }else y+=0.28f*f;
    return y-top;
}
float row_height(int i,float f,float width,ImDrawList* dl=nullptr,float x=0,float y=0){
    auto& r=m.rows[i];const float inset=f*0.65f,inner=width-2*inset;
    if(inner<=0)return 10000.f;
    float h=0.56f*f;
    h+=extent(bold,f*0.91f,r.label,inner).y+0.28f*f;
    h+=extent(regular,f,r.hint,inner).y;
    if(!r.qual.empty())h+=0.30f*f+extent(regular,0.83f*f,r.qual,inner).y;
    h+=0.52f*f;
    if(dl){
        rect(dl,x,y,width,h,card,0.30f*f);
        rect(dl,x,y+0.30f*f,0.17f*f,h-0.60f*f,r.color,0.08f*f);
        float yy=y+0.56f*f;
        yy+=block(bold,f*0.91f,r.label,inner,dl,x+inset,yy,r.color)+0.28f*f;
        yy+=block(regular,f,r.hint,inner,dl,x+inset,yy,ink);
        if(!r.qual.empty())label(dl,regular,0.83f*f,x+inset,yy+0.30f*f,amber,r.qual,inner);
    }
    return h;
}
float note_height(float f,float width,ImDrawList* dl=nullptr,float x=0,float y=0){
    if(m.note.empty())return 0;
    const float gap=0.62f*f, inset=0.54f*f, inner=width-2*inset;
    const float textH=extent(regular,0.86f*f,m.note,inner).y;
    const float labelH=extent(bold,0.86f*f,METRO_TEXT("Hinweis zur Zuordnung","Mapping note"),inner).y;
    const float h=2*inset+labelH+0.22f*f+textH;
    if(dl){
        rect(dl,x,y+gap,width,h,card,0.25f*f);
        label(dl,bold,0.86f*f,x+inset,y+gap+inset,amber,METRO_TEXT("Hinweis zur Zuordnung","Mapping note"),inner);
        label(dl,regular,0.86f*f,x+inset,y+gap+inset+labelH+0.22f*f,muted,m.note,inner);
    }
    return gap+h;
}
float footer(float f,float width,bool expanded){
    return 0.70f*f+extent(regular,0.80f*f,expanded?overflowHelp:normalHelp,width).y+0.65f*f;
}
void replan(float w,float h,bool expanded){
    const float scale=std::clamp(h/1080.f,0.67f,2.0f);
    m.margin=14.f*scale;
    const float mw=w-2*m.margin,mh=h-2*m.margin;
    const float f=std::round(17.f*scale),minF=std::round(12.f*scale);
    m.renderHints=expanded;
    if(expanded){
        m.plan=hudlayout::choose(static_cast<int>(m.rows.size()),mw,mh,f,minF,
            [](int i,float sz,float cw){return row_height(i,sz,cw);},
            [](float sz,float iw){return header(sz,iw,true);},
            [](float sz,float iw){return note_height(sz,iw);},
            [](float sz,float iw){return footer(sz,iw,true);});
        if(m.plan.width<=0 || m.plan.header+m.plan.footer>=mh){
            replan(w,h,false);return;
        }
    }else{
        m.plan={};m.plan.font=f;m.plan.width=(std::min)(mw,21.5f*f);
        const float inner=m.plan.width-2*f;
        m.plan.header=header(f,inner,false);m.plan.footer=footer(f,inner,false);
        m.plan.height=m.plan.header+m.plan.footer;m.plan.fits=m.plan.height<=mh;
    }
}
}
void hud_init_fonts(const hotkeys::Keys& keys,hotkeys::HudPosition position){
    hudPosition=position;
    normalHelp=hotkeys::help(keys);
    overflowHelp=normalHelp+METRO_TEXT("  |  Strg + Pfeil hoch/runter: Liste scrollen","  |  Ctrl + Up/Down: Scroll list");
    m.initialized=false;
    hud_load_fonts(regular,bold);
}
void hud_draw(const TrackerView& v,bool showHints,float scroll){
    if(!regular||!bold)return;
    const auto display=ImGui::GetIO().DisplaySize;
    if(display.x<260.f||display.y<220.f)return;
    const bool wantHints=showHints&&v.valid&&!v.chapter.empty();
    const bool changed=!m.initialized||!same(m.prev,v);
    if(changed||m.w!=display.x||m.h!=display.y||m.showHints!=wantHints){
        if(!m.initialized||!v.valid||v.chapter!=m.prev.chapter||m.showHints!=wantHints)m.offset=0;
        if(changed){m.prev=v;make_model(v);}
        m.w=display.x;m.h=display.y;m.showHints=wantHints;m.initialized=true;
        replan(m.w,m.h,wantHints);
    }
    const bool expanded=m.renderHints;
    const auto& p=m.plan;
    // Anchor the entire panel, not individual labels; recalculate from the
    // current viewport and panel width whenever either view is drawn.
    const float x=hudPosition==hotkeys::HudPosition::topRight?display.x-m.margin-p.width:m.margin;
    const float y=m.margin,f=p.font,iw=p.width-2*f;
    const float height=(std::min)(p.height,display.y-2*y),right=x+p.width,bottom=y+height;
    if(iw<=0||height<=0)return;
    auto* dl=ImGui::GetForegroundDrawList();
    rect(dl,x+2,y+3,p.width,height,IM_COL32(0,0,0,100),0.50f*f);
    rect(dl,x,y,p.width,height,bg,0.50f*f);
    dl->AddRect(ImVec2(x,y),ImVec2(right,bottom),edge,0.50f*f);
    rect(dl,x+f,y,p.width-2*f,2.f,amber,1.f);
    dl->PushClipRect(ImVec2(x,y),ImVec2(right,bottom),true);
    header(f,iw,expanded,dl,x+f,y);
    const float bodyTop=y+p.header,bodyBottom=bottom-p.footer;
    const bool overflowing=expanded&&p.height>height+0.1f;
    if(expanded){
        m.offset=std::clamp(m.offset+(overflowing?scroll:0.f),0.f,(std::max)(0.f,p.height-height));
        dl->PushClipRect(ImVec2(x+f,bodyTop),ImVec2(right-f,bodyBottom),true);
        int start=0;
        float maxColumnBottom=bodyTop-m.offset;
        for(int col=0;col<static_cast<int>(p.ends.size());++col){
            float xx=x+f+col*(p.columnWidth+p.gap),yy=bodyTop-m.offset;
            for(int i=start;i<p.ends[col];++i){
                row_height(i,f,p.columnWidth,dl,xx,yy);
                yy+=p.rows[i]+p.gap;
            }
            if(p.ends[col]>start)yy-=p.gap;
            maxColumnBottom=(std::max)(maxColumnBottom,yy);
            start=p.ends[col];
        }
        note_height(f,iw,dl,x+f,maxColumnBottom);
        dl->PopClipRect();
        if(overflowing){
            const float viewport=bodyBottom-bodyTop,full=viewport+p.height-height;
            if(full>0&&viewport>0){
                const float thumb=viewport*viewport/full;
                rect(dl,right-4,bodyTop,2,viewport,track,1);
                rect(dl,right-4,bodyTop+viewport*m.offset/full,2,thumb,amber,1);
            }
        }
    }
    const std::string help=overflowing?overflowHelp:normalHelp;
    label(dl,regular,0.80f*f,x+f,bodyBottom+0.70f*f,muted,help,iw);
    dl->PopClipRect();
}
