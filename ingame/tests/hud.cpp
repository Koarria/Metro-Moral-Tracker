#include "hud.h"
#include "forecast.h"
#include "imgui.h"
#include <cassert>
#include <iostream>
#include <map>
#include <set>
#include <cmath>
void hud_load_fonts(ImFont*& regular,ImFont*& bold){static ImFont f;regular=&f;bold=&f;}
static void render(const TrackerView& v,bool show,int w,int h,float scroll=0){
    ImGui::io.DisplaySize=ImVec2(static_cast<float>(w),static_cast<float>(h));
    ImGui::draw.texts.clear();ImGui::draw.clips.clear();ImGui::draw.rects.clear();
    hud_draw(v,show,scroll);
    assert(ImGui::draw.clips.empty());
#ifdef METRO_HUD_ENGLISH
    // Current English catalog, chapter names, controls, and dynamic text are ASCII.
    for(const auto& t:ImGui::draw.texts){
        for(unsigned char c:t.text)assert(c<128);
        for(const auto* german:{"MORALPUNKTE","Gutes Ende","Hinweise","Aufgaben:","Schwelle","Obergrenze","Ereignis","Vermeiden","Erledigt","Zuordnung"})
            assert(t.text.find(german)==std::string::npos);
    }
#endif
}
static bool contains(const std::string& str){
    for(auto& d:ImGui::draw.texts)if(d.text==str)return true;
    return false;
}
static void check_visible(int w,int h){
    for(auto& t:ImGui::draw.texts){
        assert(t.clipMin.x>=-1&&t.clipMin.y>=-1&&t.clipMax.x<=w+1&&t.clipMax.y<=h+1);
        assert(t.pos.x>=t.clipMin.x-1&&t.pos.y>=t.clipMin.y-1);
        assert(t.pos.x+t.size.x<=t.clipMax.x+2&&t.pos.y+t.size.y<=t.clipMax.y+2);
    }
}
static bool near(float a,float b){return std::fabs(a-b)<0.1f;}
static void check_anchor(int w,int h,hotkeys::HudPosition position){
    const auto& rects=ImGui::draw.rects;
    assert(rects.size()>=3);
    const auto& panel=rects[1]; // shadow, panel, border precede content
    const float margin=14.f*std::clamp(h/1080.f,0.67f,2.0f);
    assert(near(panel.min.y,margin));
    assert(panel.min.x>=margin-0.1f&&panel.max.x<=w-margin+0.1f);
    assert(panel.max.y<=h-margin+0.1f);
    if(position==hotkeys::HudPosition::topLeft)assert(near(panel.min.x,margin));
    else assert(near(panel.max.x,w-margin));
}
static void check_translation(const ImDrawList& left,const ImDrawList& right,int w){
    // Identical panel geometry, text, colors, and clipping, translated horizontally only.
    assert(left.rects.size()==right.rects.size()&&left.texts.size()==right.texts.size());
    const float shift=w-left.rects[1].max.x-left.rects[1].min.x;
    for(std::size_t i=0;i<left.rects.size();++i){
        const auto& a=left.rects[i];const auto& b=right.rects[i];
        assert(near(b.min.x,a.min.x+shift)&&near(b.max.x,a.max.x+shift));
        assert(near(a.min.y,b.min.y)&&near(a.max.y,b.max.y));
        assert(a.color==b.color&&a.filled==b.filled&&near(a.rounding,b.rounding));
    }
    for(std::size_t i=0;i<left.texts.size();++i){
        const auto& a=left.texts[i];const auto& b=right.texts[i];
        assert(a.text==b.text&&near(a.size.x,b.size.x)&&near(a.size.y,b.size.y));
        assert(near(b.pos.x,a.pos.x+shift)&&near(a.pos.y,b.pos.y));
        assert(near(b.clipMin.x,a.clipMin.x+shift)&&near(b.clipMax.x,a.clipMax.x+shift));
        assert(near(a.clipMin.y,b.clipMin.y)&&near(a.clipMax.y,b.clipMax.y));
    }
}
static TrackerView sample(const std::string& chapter,const std::vector<Record>& rr){
    TrackerView v;v.valid=true;v.chapter=chapter;v.records=rr;
    for(const auto& r:rr){v.total+=r.first;if(r.first>0)v.positive+=r.first;else v.negative-=r.first;}
    v.count=static_cast<int>(rr.size());v.change="New events: 1 | net 1";return v;
}
int main(){
    hud_init_fonts();
    std::map<std::string,std::vector<const Task*>> chapters;
    for(auto& t:tasks)chapters[t.chapter].push_back(&t);
    unsigned cases=0;
    for(auto& chapter:chapters){
        std::vector<Record> rr;
        // A plausible save with approximately half of eligible positive events.
        int i=0;
        for(auto& t:tasks)if(t.points>0&&moralforecast::order(t.chapter)<=moralforecast::order(chapter.first)&&i++%2==0)
            rr.emplace_back(t.points,t.id);
        const auto v=sample(chapter.first,rr);
        for(auto res:{std::pair<int,int>{1280,720},{1920,1080},{2560,1440},{3840,2160},{3440,1440}}){
            render(v,false,res.first,res.second);
            assert(contains(std::to_string(v.total)+" / 110"));
            auto f=moralforecast::forecast(v.records,v.chapter);
            assert(f.known());
            assert(!contains(METRO_TEXT("Gutes Ende: Prognose unbekannt","Good ending: Forecast unavailable")));
            for(auto* t:chapter.second)assert(!contains(t->hint));
            check_visible(res.first,res.second);
            render(v,true,res.first,res.second);
            for(auto* t:chapter.second)assert(contains(t->hint));
            for(auto& n:notes)if(chapter.first==n.chapter)assert(contains(n.text));
            check_visible(res.first,res.second);
            ++cases;
        }
    }
    // Check exact numbers, state transitions and screenshot scenario.
    std::map<int,std::vector<Record>> dp{{0,{}}};
    for(auto& t:tasks)if(t.points>0&&moralforecast::order(t.chapter)<moralforecast::order("Bolshoi")){
        for(int instance=0;instance<t.instances;++instance){
            auto old=dp;
            for(auto& entry:old)if(entry.first+t.points<=38&&!dp.count(entry.first+t.points)){
                auto list=entry.second;list.emplace_back(t.points,t.id);dp.emplace(entry.first+t.points,std::move(list));
            }
        }
    }
    assert(dp.count(38));auto records=dp[38];
    std::vector<Record> here;
    for(auto& t:tasks)if(std::string(t.chapter)=="Bolshoi"&&t.points==1)here.emplace_back(t.points,t.id);
    assert(here.size()>=2);records.push_back(here[0]);auto bolshoi=sample("Bolshoi",records);
    render(bolshoi,false,1920,1080);
    assert(contains("39 / 110"));
    assert(contains(METRO_TEXT("Gutes Ende: theoretisch möglich","Good ending: Theoretically possible")));
    assert(contains(METRO_TEXT("Max. offene Pluspunkte: 146\nObergrenze: 185  |  49% der Restpunkte nötig","Max. remaining positive points: 146\nUpper bound: 185  |  49% of remaining points needed")));
    check_visible(1920,1080);
    render(bolshoi,true,1920,1080);
    assert(contains(METRO_TEXT("Max. +11 hier  |  +135 später. Verpasste Gelegenheiten im laufenden Kapitel können enthalten sein.","Max. +11 here  |  +135 later. May include missed opportunities in this chapter.")));
    for(auto* t:chapters["Bolshoi"])assert(contains(t->hint));
    check_visible(1920,1080);
    records.push_back(here[1]);auto gained=sample("Bolshoi",records);
    render(gained,false,1920,1080);
    assert(contains("40 / 110"));
    assert(contains(METRO_TEXT("Max. offene Pluspunkte: 145\nObergrenze: 185  |  49% der Restpunkte nötig","Max. remaining positive points: 145\nUpper bound: 185  |  49% of remaining points needed")));
    check_visible(1920,1080);
    render(bolshoi,false,1920,1080); // checkpoint rollback
    assert(contains("39 / 110"));
    assert(contains(METRO_TEXT("Max. offene Pluspunkte: 146\nObergrenze: 185  |  49% der Restpunkte nötig","Max. remaining positive points: 146\nUpper bound: 185  |  49% of remaining points needed")));
    auto late=sample("D6",{});render(late,false,1920,1080);
    assert(contains(METRO_TEXT("Gutes Ende: laut Katalog nicht erreichbar","Good ending: Unreachable according to catalog")));
    assert(contains(METRO_TEXT("Max. offene Pluspunkte: 1\nObergrenze: 1  |  Selbst dann fehlen 109","Max. remaining positive points: 1\nUpper bound: 1  |  Still short by 109")));
    check_visible(1920,1080);
    std::map<int,std::vector<Record>> finalDp{{0,{}}};
    for(auto& t:tasks)if(t.points>0&&std::string(t.chapter)!="D6")for(int j=0;j<t.instances;++j){
        auto old=finalDp;
        for(auto& entry:old)if(entry.first+t.points<=110&&!finalDp.count(entry.first+t.points)){
            auto list=entry.second;list.emplace_back(t.points,t.id);finalDp.emplace(entry.first+t.points,std::move(list));
        }
    }
    assert(finalDp.count(109)&&finalDp.count(110));
    const auto oneShort=sample("D6",finalDp[109]);render(oneShort,false,1920,1080);
    assert(contains(METRO_TEXT("Gutes Ende: theoretisch möglich","Good ending: Theoretically possible")));
    assert(contains(METRO_TEXT("Max. offene Pluspunkte: 1\nObergrenze: 110  |  100% der Restpunkte nötig","Max. remaining positive points: 1\nUpper bound: 110  |  100% of remaining points needed")));
    render(sample("D6",finalDp[110]),false,1920,1080);
    assert(contains(METRO_TEXT("Gutes Ende: Schwelle erreicht","Good ending: Threshold reached")));
    auto loss=finalDp[109];loss.emplace_back(-1,"karma_l20_wounded_kill");
    render(sample("D6",loss),false,1920,1080);
    assert(contains(METRO_TEXT("Gutes Ende: laut Katalog nicht erreichbar","Good ending: Unreachable according to catalog")));
    assert(contains(METRO_TEXT("Max. offene Pluspunkte: 1\nObergrenze: 109  |  Selbst dann fehlen 1","Max. remaining positive points: 1\nUpper bound: 109  |  Still short by 1")));
    check_visible(1920,1080);
    std::vector<Record> full;
    for(auto& t:tasks)if(t.points>0)for(int j=0;j<t.instances;++j)full.emplace_back(t.points,t.id);
    auto reached=sample("D6",full);render(reached,false,1920,1080);
    assert(contains(METRO_TEXT("Gutes Ende: Schwelle erreicht","Good ending: Threshold reached")));
    assert(contains(METRO_TEXT("Max. offene Pluspunkte: 0\nObergrenze: 202","Max. remaining positive points: 0\nUpper bound: 202")));
    check_visible(1920,1080);
    auto unknown=sample("D6",{{1,"unbekannt"}});render(unknown,false,1920,1080);
    assert(contains(METRO_TEXT("Gutes Ende: Prognose unbekannt","Good ending: Forecast unavailable")));
    assert(contains(METRO_TEXT("Unbekannte oder zusätzliche Ereignisse: 1","Unknown or extra events: 1")));
    assert(!contains(METRO_TEXT("Max. offene Pluspunkte: 0\nObergrenze: 202","Max. remaining positive points: 0\nUpper bound: 202")));
    check_visible(1920,1080);
    auto inconsistent=bolshoi;++inconsistent.total;render(inconsistent,false,1920,1080);
    assert(contains(METRO_TEXT("Punktedaten stimmen nicht überein","Moral point data does not match")));
    check_visible(1920,1080);
    TrackerView invalid;
    render(invalid,true,1920,1080);
    assert(contains(METRO_TEXT("Warte auf lesbare Kampagnendaten ...","Waiting for campaign data ..."))&&!contains("40 / 110")&&!contains(METRO_TEXT("Gutes Ende: Prognose unbekannt","Good ending: Forecast unavailable")));
    for(auto& t:tasks)assert(!contains(t.hint));
    assert(contains(METRO_TEXT("F9 Hinweise  |  F10 HUD","F9 Hints  |  F10 HUD")));
    // Independently check translated strings across status and task branches.
    for(auto status : {
        std::pair<const char*,const char*>{"Unsupported EXE or hash read failed",METRO_TEXT("Spielversion nicht unterstützt / Hash nicht lesbar","Unsupported game version / cannot read hash")},
        {"Tracker worker stopped (exception)",METRO_TEXT("Tracker wurde wegen eines Fehlers gestoppt","Tracker stopped due to an error")},
        {"Confirming campaign data",METRO_TEXT("Spielstand wird bestätigt ...","Confirming campaign data ...")},
        {"Waiting for level code",METRO_TEXT("Spielversion wird geprüft ...","Checking game version ...")}
    }){
        auto v=invalid;v.status=status.first;render(v,false,1920,1080);
        assert(contains(status.second));check_visible(1920,1080);
    }
    auto partial=sample("Venice",{{1,"karma_l09_beggar_ammo"}});
    partial.change="New events: 2 | net -1";
    render(partial,true,1920,1080);
    assert(contains(METRO_TEXT("MORALPUNKTE","MORAL POINTS")));
    assert(contains(METRO_TEXT("+1  |  Teilweise  1/2","+1  |  Partial  1/2")));
    assert(contains(METRO_TEXT("Neu: 2 Ereignisse | Netto -1","New: 2 events | Net -1")));
    assert(contains(METRO_TEXT("Noch 109 bis zur Schwelle","Need 109 more to reach threshold")));
    assert(contains(METRO_TEXT("+1 erhalten   -0 verloren","+1 gained   -0 lost")));
    auto complete=sample("Sparta",{{1,"karma_l00_1_guitar_use"}});
    complete.change="Save / event list changed";
    render(complete,true,1920,1080);
    assert(contains(METRO_TEXT("+1  |  Erledigt  1/1","+1  |  Completed  1/1")));
    assert(contains(METRO_TEXT("+1  |  Offen  0/1","+1  |  Open  0/1")));
    assert(contains(METRO_TEXT("Spielstand / Ereignisliste geändert","Save / event list changed")));
    render(sample("Reich",{}),true,1920,1080);
    assert(contains(METRO_TEXT("-6  |  Vermeiden  0/1","-6  |  Avoid  0/1")));
    render(sample("Reich",{{-6,"karma_l02_captive_kill"}}),true,1920,1080);
    assert(contains(METRO_TEXT("-6  |  Verlust  1/1","-6  |  Lost  1/1")));
    render(sample("Facility",{}),true,1920,1080);
    assert(contains(METRO_TEXT("Zuordnung vorläufig","Provisional mapping")));
    assert(contains(METRO_TEXT("Auslöser nicht bestätigt","Trigger unconfirmed")));
    assert(contains(METRO_TEXT("Hinweis zur Zuordnung","Mapping note")));
    render(sample("Sparta",{{1,"karma_l00_2_train_end"}}),false,1920,1080);
    assert(contains(METRO_TEXT("Kapitel und Ereignisliste widersprechen sich","Chapter and event list are inconsistent")));
    render(sample("Unknown",{}),false,1920,1080);
    assert(contains(METRO_TEXT("Kapitel nicht im Hauptspielkatalog","Chapter not in main campaign catalog")));
    // Both views display the configured symbolic key names, including invalid data state.
    hud_init_fonts({0x77,0x7A});
    for(bool show:{false,true}){
        render(bolshoi,show,1920,1080);
        assert(contains(METRO_TEXT("F8 Hinweise  |  F11 HUD","F8 Hints  |  F11 HUD")));
        assert(!contains(METRO_TEXT("F9 Hinweise  |  F10 HUD","F9 Hints  |  F10 HUD")));
        check_visible(1920,1080);
    }
    hud_init_fonts({0x08,0x22}); // longer key names also fit all normal layouts
    unsigned customCases=0;
    for(auto& chapter:chapters){
        const auto v=sample(chapter.first,{});
        for(auto res:{std::pair<int,int>{1280,720},{1920,1080},{2560,1440},{3840,2160},{3440,1440}}){
            for(bool show:{false,true}){
                render(v,show,res.first,res.second);
                assert(contains(METRO_TEXT("Backspace Hinweise  |  PageDown HUD","Backspace Hints  |  PageDown HUD")));
                check_visible(res.first,res.second);
            }
            ++customCases;
        }
    }
    using Position=hotkeys::HudPosition;
    unsigned positionCases=0;
    for(auto& chapter:chapters){
        const auto v=sample(chapter.first,{});
        for(auto res:{std::pair<int,int>{1280,720},{1920,1080},{2560,1440},{3840,2160},{3440,1440}}){
            for(bool show:{false,true}){
                const auto keys=hotkeys::Keys{0x08,0x22};
                hud_init_fonts(keys,Position::topLeft);
                render(v,show,res.first,res.second);
                check_anchor(res.first,res.second,Position::topLeft);
                const auto left=ImGui::draw;
                hud_init_fonts(keys,Position::topRight);
                render(v,show,res.first,res.second);
                check_anchor(res.first,res.second,Position::topRight);
                check_visible(res.first,res.second);
                check_translation(left,ImGui::draw,res.first);
                ++positionCases;
            }
        }
    }
    // Existing right anchor must follow changes in panel/viewport width without reinitialization.
    hud_init_fonts({},Position::topRight);
    for(auto res:{std::pair<int,int>{1920,1080},{800,600},{3840,2160},{320,240},{1280,720}}){
        for(bool show:{false,true}){
            render(bolshoi,show,res.first,res.second);
            check_anchor(res.first,res.second,Position::topRight);
        }
        render(invalid,true,res.first,res.second);
        check_anchor(res.first,res.second,Position::topRight);
    }
    // Find a small viewport with overflow. Compare clipped and scrolled geometry.
    bool scrollChecked=false;
    for(int w:{280,320,400,480,640})for(int h:{240,280,320,360,400,480}){
        if(scrollChecked)break;
        hud_init_fonts({},Position::topLeft);
        render(bolshoi,true,w,h,100);
        if(!contains(METRO_TEXT("F9 Hinweise  |  F10 HUD  |  Strg + Pfeil hoch/runter: Liste scrollen","F9 Hints  |  F10 HUD  |  Ctrl + Up/Down: Scroll list")))continue;
        const auto smallLeft=ImGui::draw;
        hud_init_fonts({},Position::topRight);
        render(bolshoi,true,w,h,100);
        check_anchor(w,h,Position::topRight);
        check_translation(smallLeft,ImGui::draw,w);
        assert(contains(METRO_TEXT("F9 Hinweise  |  F10 HUD  |  Strg + Pfeil hoch/runter: Liste scrollen","F9 Hints  |  F10 HUD  |  Ctrl + Up/Down: Scroll list")));
        scrollChecked=true;
    }
    assert(scrollChecked);
    // Unknown data has the same anchor, too.
    hud_init_fonts({},Position::topLeft);
    render(invalid,true,1920,1080);
    const auto unavailableLeft=ImGui::draw;
    hud_init_fonts({},Position::topRight);
    render(invalid,true,1920,1080);
    check_translation(unavailableLeft,ImGui::draw,1920);
    std::cout<<positionCases<<" left/right HUD geometry comparisons (both views), resize and scroll tests passed\n";
    std::cout<<cases<<" mock HUD scenarios passed; spoiler and unavailable checks passed\n";
    std::cout<<customCases<<" custom hotkey HUD scenarios passed\n";
}
