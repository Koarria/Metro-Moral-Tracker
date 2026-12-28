#pragma once
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cstdint>
#include "catalog.h"
using Record=std::pair<int32_t,std::string>;
struct Delta {std::vector<Record> added,removed;};
inline Delta diff(const std::vector<Record>& old,const std::vector<Record>& now){
 std::map<Record,int> counts;for(auto& r:old)++counts[r];Delta d;
 for(auto& r:now){if(counts[r]>0)--counts[r];else d.added.push_back(r);}
 for(auto& r:old)if(counts[r]>0){d.removed.push_back(r);--counts[r];}
 return d;
}
inline int actual(const std::vector<Record>& records,const Task& t){return static_cast<int>(std::count(records.begin(),records.end(),Record{t.points,t.id}));}
struct Progress {int done=0,max=0,penalties=0,overflow=0,points=0,maximum=0;};
inline Progress progress(const std::vector<Record>& records,const std::string& chapter){Progress p;for(auto& t:tasks)if(chapter==t.chapter){int a=actual(records,t),n=(std::min)(a,t.instances);p.overflow+=a-n;if(t.points>0){p.done+=n;p.max+=t.instances;p.points+=n*t.points;p.maximum+=t.instances*t.points;}else p.penalties+=n;}return p;}
