#include "hud_layout.h"
#include "catalog.h"
#include <cassert>
#include <map>
#include <string>
#include <iostream>
#include <cstring>
int main(){
    std::map<std::string,std::vector<const Task*>> chapters;
    for(auto& t:tasks)chapters[t.chapter].push_back(&t);
    assert(chapters.size()==30);
    std::size_t cases=0;
    for(auto& pair:chapters){
        const auto& rows=pair.second;
        for(auto resolution:{std::pair<int,int>{1280,720},{1920,1080},{2560,1440},{3840,2160},{3440,1440}}){
            const float scale=std::clamp(resolution.second/1080.f,0.67f,2.0f);
            const float mw=resolution.first-28*scale,mh=resolution.second-28*scale;
            const auto plan=hudlayout::choose(static_cast<int>(rows.size()),mw,mh,std::round(17*scale),std::round(12*scale),
                [&](int i,float f,float w){
                    // Deliberately approximate, conservative text wrapping.
                    float lines=std::ceil(std::strlen(rows[i]->hint)*0.55f*f/(w-1.3f*f))+1;
                    return (2.9f+lines+(std::string(rows[i]->confidence)=="guide"?0.f:1.f))*f;
                },[](float f,float){return f*14.f;},
                [&](float f,float w){
                    for(auto& n:notes)if(pair.first==n.chapter)return f*(3.f+std::ceil(std::strlen(n.text)*0.50f*f/w));
                    return 0.f;
                },[](float f,float){return 2.4f*f;});
            assert(plan.fits&&plan.height<=mh&&plan.width<=mw&&plan.columnWidth>0);
            assert(plan.ends.back()==static_cast<int>(rows.size()));
            int start=0;for(int e:plan.ends){assert(e>start);start=e;}
            assert(plan.rows.size()==rows.size());
            ++cases;
        }
    }
    // When fitting is physically impossible, the planner retains every row
    // and returns a scrollable fallback, not pages or truncated tasks.
    auto tiny=hudlayout::choose(13,250,100,14,12,
        [](int,float,float){return 70.f;},[](float,float){return 40.f;},
        [](float,float){return 30.f;},[](float,float){return 20.f;});
    assert(!tiny.fits&&tiny.ends.back()==13&&tiny.height>100);
    auto ends=hudlayout::balance({100,10,10,100},2,0);
    assert(ends==std::vector<int>({2,4}));
    std::cout<<cases<<" layout scenarios and fallback tests passed\n";
}
