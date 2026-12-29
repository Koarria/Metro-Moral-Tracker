#pragma once
#include <string>
#include <cstdint>
#include <algorithm>
namespace hud {
struct Hints {
    bool visible=false;
    std::string level;
    std::uint64_t player=0;
    bool available=false;
    void update(std::string key,std::uint64_t who,bool ready){
        if(!ready||key!=level||who!=player){visible=false;}
        level=ready?std::move(key):std::string{};player=ready?who:0;available=ready;
    }
    void toggle(){if(available)visible=!visible;}
};
}
