#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <map>
namespace tracker {
using Addr=std::uint64_t;
inline constexpr const char* outcome_heading="KAPITEL · MINDESTENS 2 NÖTIG";
inline constexpr const char* outcome_chapters[]={"Wolga","Kaspische Wüste","Taiga"};
struct Memory {
    virtual ~Memory()=default;
    virtual bool read(Addr,void*,std::size_t)=0;
};
struct Signature {Addr rva; const char* hex;};
extern const Signature point_signatures[8],level_signatures[2],achievement_signatures[7];
bool verify(Memory&,Addr,const Signature&);
struct Record {
    std::int32_t points; std::uint32_t handle;
    bool operator==(const Record& r) const {return points==r.points&&handle==r.handle;}
};
enum class Presence {unknown,absent,present};
enum class Companion {unknown,pending,active,positive,missing,conflict};
enum class State {waiting,incompatible,other_map,ready};
struct Snapshot {
    Addr player=0,point_ptr=0,achievement_ptr=0;
    std::string level;
    std::vector<Record> records;
    std::vector<std::uint8_t> achievement_raw;
    std::array<Presence,6> markers{};
    bool achievements_valid=false;
    bool operator==(const Snapshot& r) const;
};
enum class Mark {none,done,likely,deduction,likely_deduction,failed,unclear};
struct Task {
    const char* key; const char* label; const char* note;
    std::vector<int> points; bool approximate;
};
struct TaskStatus {
    Mark mark=Mark::none;
    std::vector<int> points;
    int count=1;
    bool lower_bound=false;
    bool operator==(const TaskStatus& o)const{return mark==o.mark&&points==o.points&&count==o.count&&lower_bound==o.lower_bound;}
};
struct TaskResult {
    bool valid=false,counter_verified=false;
    std::map<std::string,TaskStatus> marks;
    int unattributed_loss=0;
};
struct View {
    State state=State::waiting;
    std::string chapter,goal,forecast,level;
    Addr player=0;
    TaskResult tasks;
    int score=0,earned=0,lost=0,threshold=0,positive=0;
    bool score_ready=false,estimated=false,impossible=false,forecast_valid=false,forecast_good=false,forecast_bad=false;
    std::array<Companion,3> companions{};
};
bool capture(Memory&,Addr,Snapshot&);
View model(const Snapshot&);
}
