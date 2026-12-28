#pragma once
#include "events.h"
#include "layout.h"
#include <cstddef>
#include <cstdint>
#include <limits>

// Same optimistic catalog forecast as external tracker 1.2.0.
// No prediction from net score alone. All record IDs, values and counts must match.
namespace moralforecast {
inline constexpr int threshold=110;
enum class Status { unknown, reached, possible, insufficient };
enum class Reason { none, unmatched, chapterUnknown, futureRecords, totalMismatch };
struct Forecast {
    Status status=Status::unknown;
    Reason reason=Reason::none;
    int64_t total=0, missing=threshold, reserve=0;
    int64_t remaining=0, currentRemaining=0, futureRemaining=0, finalUpper=0;
    int64_t requiredPercent=-1;
    int64_t pastPositivePercent=-1;
    int unmatched=0;
    bool known()const{return status!=Status::unknown;}
};
inline int order(const std::string& chapter){
    int i=0;
    // The verified map table is in campaign order and uses the same EN names as tasks.
    for(const auto& map:maps){if(chapter==map.second)return i;++i;}
    return -1;
}
inline Forecast forecast(const std::vector<Record>& records,const std::string& current){
    Forecast f;
    std::map<Record,int> awarded,capacity;
    for(const auto& r:records){f.total+=r.first;++awarded[r];}
    f.missing=(std::max)(int64_t{0},threshold-f.total);
    f.reserve=(std::max)(int64_t{0},f.total-threshold);
    for(const auto& t:tasks)capacity.emplace(Record{t.points,t.id},t.instances);
    for(const auto& r:awarded){
        const auto cap=capacity.find(r.first);
        const int known=cap==capacity.end()?0:cap->second;
        f.unmatched+=(std::max)(0,r.second-known);
    }
    if(f.unmatched){f.reason=Reason::unmatched;return f;}
    const int chapter=order(current);
    if(chapter<0){f.reason=Reason::chapterUnknown;return f;}
    // An event from any later chapter indicates a mismatched selection/snapshot.
    for(const auto& t:tasks){
        const auto it=awarded.find(Record{t.points,t.id});
        if(it!=awarded.end() && it->second>0 && order(t.chapter)>chapter){
            f.reason=Reason::futureRecords;return f;
        }
    }
    int64_t pastMax=0,pastPositive=0;
    for(const auto& t:tasks){
        if(t.points<=0)continue; // negative opportunities never increase the bound
        const int idx=order(t.chapter);
        if(idx<0){f.reason=Reason::chapterUnknown;return f;}
        const auto it=awarded.find(Record{t.points,t.id});
        const int n=it==awarded.end()?0:it->second;
        const int64_t unearned=static_cast<int64_t>(t.points)*(t.instances-n);
        if(idx<chapter){
            pastMax+=static_cast<int64_t>(t.points)*t.instances;
            pastPositive+=static_cast<int64_t>(t.points)*n;
        }else if(idx==chapter)f.currentRemaining+=unearned;
        else f.futureRemaining+=unearned;
    }
    f.remaining=f.currentRemaining+f.futureRemaining;
    f.finalUpper=f.total+f.remaining;
    if(f.missing==0)f.requiredPercent=0;
    else if(f.remaining>0)f.requiredPercent=(f.missing*100+f.remaining-1)/f.remaining;
    if(pastMax>0)f.pastPositivePercent=pastPositive*100/pastMax;
    f.status=f.missing==0?Status::reached:f.finalUpper>=threshold?Status::possible:Status::insufficient;
    return f;
}
}
