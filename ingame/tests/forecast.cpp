#include "forecast.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
#include <set>
#include <stdexcept>
using namespace moralforecast;
static std::vector<std::string> split(const std::string& str,char delim){
    std::vector<std::string> out;std::string value;
    std::istringstream ss(str);
    while(std::getline(ss,value,delim))out.push_back(value);
    if(!str.empty()&&str.back()==delim)out.emplace_back();
    return out;
}
static std::string status(Status s){
    switch(s){case Status::reached:return "reached";case Status::possible:return "possible";
    case Status::insufficient:return "insufficient";default:return "unknown";}
}
int main(int argc,char** argv){
    assert(argc==2);std::ifstream in(argv[1]);assert(in.is_open());
    std::string line;int cases=0;
    while(std::getline(in,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        auto a=split(line,'\t');assert(a.size()==14);
        std::vector<Record> records;
        if(!a[13].empty())for(auto& part:split(a[13],';')){
            const auto delim=part.find(',');assert(delim!=std::string::npos);
            records.emplace_back(std::stoi(part.substr(0,delim)),part.substr(delim+1));
        }
        auto f=forecast(records,a[1]);auto val=[&](size_t i){return std::stoll(a[i]);};
        bool valid=status(f.status)==a[2]&&f.total==val(3)&&f.missing==val(4)&&f.reserve==val(5)&&f.unmatched==val(12);
        if(f.known()){
            valid=valid&&f.remaining==val(6)&&f.currentRemaining==val(7)&&f.futureRemaining==val(8)
                &&f.finalUpper==val(9)&&f.requiredPercent==val(10)&&f.pastPositivePercent==val(11);
        }else valid=valid&&val(6)==-1&&val(7)==-1&&val(8)==-1&&val(9)==-1;
        if(!valid){std::cerr<<"Mismatch in "<<a[0]<<" status="<<status(f.status)<<" total="<<f.total<<" remaining="<<f.remaining<<"\n";return 1;}
        ++cases;
    }
    assert(cases>=450);
    // Verify map ordering and catalog integrity independently of the fixture data.
    int idx=0;std::set<std::string> chapterNames;
    for(const auto& m:maps){assert(order(m.second)==idx++);assert(chapterNames.insert(m.second).second);}
    assert(idx==30);
    assert(order("Not a map")==-1);
    auto unknown=forecast({{1,"not_in_catalog"}},"Sparta");
    assert(!unknown.known()&&unknown.reason==Reason::unmatched);
    assert(forecast({}, "Not a map").reason==Reason::chapterUnknown);
    assert(forecast({{5,"karma_l19_moskvin_reveal"}},"Sparta").reason==Reason::futureRecords);
    std::cout<<cases<<" external Python forecast parity cases passed\n";
}
