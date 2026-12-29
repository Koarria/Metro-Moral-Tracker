#include "events.h"
#include <cassert>
#include <iostream>
// Live-confirmed Facility mapping: the numeric IDs do not follow route order.
static void facility_regression() {
    struct Expected { const char* id; int points; const char* cue; };
    const Expected expected[] = {
        {"karma_l03_2_talk_2", 1, METRO_TEXT("misshandelt", "mistreated")},
        {"karma_l03_2_talk_3", 1, METRO_TEXT("Spind", "locker")},
        {"karma_l03_2_loot_no_kill", 3, METRO_TEXT("Pistole", "pistol")},
        {"karma_l03_2_talk_1", 1, METRO_TEXT("Elektriker", "electrician")},
        {"karma_l03_2_farm_no_kill", 2, METRO_TEXT("Wandloch", "hole in the wall")},
        {"karma_l03_2_talk_4", 1, METRO_TEXT("Hinrichtung", "execution")},
    };
    size_t index = 0;
    for (const auto& t : tasks) {
        if (std::string(t.chapter) != "Facility") continue;
        for (size_t j = 0; j < sizeof(expected)/sizeof(*expected); ++j) {
            if (std::string(t.id) != expected[j].id) continue;
            assert(j == index++);
            assert(t.points == expected[j].points);
            assert(std::string(t.hint).find(expected[j].cue) != std::string::npos);
            assert(std::string(t.confidence) == "guide");
            const std::vector<Record> observed{{t.points, t.id}};
            assert(actual(observed,t)==1);
            for (const auto& other : tasks) {
                if (std::string(other.chapter) == "Facility" && std::string(other.id) != t.id)
                    assert(actual(observed,other)==0);
            }
        }
    }
    assert(index == sizeof(expected)/sizeof(*expected));
    std::cout << "Facility live-mapping regression passed\n";
}
int main(){facility_regression();assert(sizeof(tasks)/sizeof(*tasks)==150);int n=0,pos=0,neg=0;for(auto&t:tasks){n+=t.instances;(t.points>0?pos:neg)+=t.points*t.instances;}assert(n==151&&pos==202&&neg==-108);for(auto&t:tasks){std::vector<Record> r;assert(actual(r,t)==0);r.emplace_back(t.points,t.id);assert(actual(r,t)==1);r.emplace_back(t.points,t.id);assert(actual(r,t)==2);auto d=diff({},r);assert(d.added.size()==2&&d.removed.empty());d=diff(r,{r[0]});assert(d.removed.size()==1&&d.added.empty());assert(diff(r,r).added.empty());auto p=progress(r,t.chapter);assert(p.overflow==2-std::min(2,t.instances));assert(p.done==(t.points>0?std::min(2,t.instances):0));assert(p.penalties==(t.points<0?std::min(2,t.instances):0));}assert(diff({{1,"a"},{-1,"b"}},{{-1,"b"},{1,"a"}}).added.empty());std::cout<<"Catalog and event tests passed\n";}
