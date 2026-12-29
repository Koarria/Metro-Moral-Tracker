#pragma once
#include <string>
#include <cstdint>
#include <algorithm>
namespace hud {
constexpr int per_page=4;
inline int pages(std::size_t count){return std::max(1,int((count+per_page-1)/per_page));}
struct Hints {
    bool visible=false;
    int page=0;
    std::string level;
    std::uint64_t player=0;
    bool available=false;
    void update(std::string key,std::uint64_t who,bool ready){
        if(!ready||key!=level||who!=player){visible=false;page=0;}
        level=ready?std::move(key):std::string{};player=ready?who:0;available=ready;
    }
    void toggle(){if(available){visible=!visible;if(visible)page=0;}}
    void turn(int delta,int count){if(available&&visible)page=std::clamp(page+delta,0,count-1);}
};
}
