#include "tracker_core.h"
#include <map>
#include <cstring>
#include <cassert>
#include <iostream>
using namespace tracker;
constexpr Addr B=0x140000000,R=0x20000000,M=0x21000000,P=0x22000000,LIST=0x23000000,BANK=0x25000000;
constexpr Addr AR=0x26000000,AM=0x27000000,AL=0x28000000,V=B+0x1050000,G=B+0x2000;
struct Fake:Memory{
    std::map<Addr,std::uint8_t> bytes;
    bool read(Addr a,void* out,std::size_t n) override{
        auto* d=static_cast<std::uint8_t*>(out);
        for(std::size_t i=0;i<n;++i){auto it=bytes.find(a+i);if(it==bytes.end())return false;d[i]=it->second;}
        return true;
    }
    void write(Addr a,const void* p,std::size_t n){
        auto* d=static_cast<const std::uint8_t*>(p);for(std::size_t i=0;i<n;++i)bytes[a+i]=d[i];
    }
    template<class T> void put(Addr a,T v){write(a,&v,sizeof v);}
    void sig(const Signature& s){
        for(std::size_t i=0;i<std::strlen(s.hex)/2;++i){
            auto d=[](char c){return c<='9'?c-'0':c-'a'+10;};
            put<std::uint8_t>(B+s.rva+i,std::uint8_t(d(s.hex[2*i])*16+d(s.hex[2*i+1])));
        }
    }
    void vec(Addr a,Addr p,std::uint16_t n,std::uint16_t cap=16){
        put(a,p);put(a+8,cap);put(a+10,n);
    }
    void str(std::uint32_t h,const std::string& s){
        put(B+0x1696410+(h>>24)*8,BANK);
        auto a=BANK+(h&0xffffff);
        put<std::uint32_t>(a+8,1);put<std::uint32_t>(a+12,0);
        put<std::uint16_t>(a+16,std::uint16_t(s.size()));
        put<std::uint8_t>(a+18,0);put<std::uint8_t>(a+19,std::uint8_t(h>>24));
        write(a+20,s.c_str(),s.size()+1);
    }
    void map(const std::string& s){str(0x02000400,s);put<std::uint32_t>(R+0xf8,0x02000400);}
    void points(std::initializer_list<int> values){
        vec(P+0x3668,LIST,std::uint16_t(values.size()));
        Addr a=LIST;for(auto v:values){put<std::int32_t>(a,v);put<std::uint32_t>(a+4,0);a+=8;}
    }
    void achievements(std::initializer_list<std::string> values){
        vec(AM+0x38,AL,std::uint16_t(values.size()));
        Addr a=AL;std::uint32_t h=0x02000800;
        for(auto& v:values){str(h,v);put(a,h);put<std::int32_t>(a+4,0);put<std::int32_t>(a+8,1);h+=0x100;a+=12;}
    }
};
Fake fixture(){
    Fake m;
    for(auto& s:point_signatures)m.sig(s);
    for(auto& s:level_signatures)m.sig(s);
    for(auto& s:achievement_signatures)m.sig(s);
    m.put(B+0x1696ce0,R);m.put(R+0x28,M);m.put(M,V);m.put(V+0x860,G);m.put(M+0x18,P);m.put(P,V+0x2000);
    std::uint8_t code[24];std::memset(code,0x90,sizeof code);
    code[0]=0x48;code[1]=0x8b;code[2]=0x41;code[3]=0x18;code[4]=0xc3;m.write(G,code,sizeof code);
    m.put(B+0x1696cd0,AR);m.put(AR+0x28,AM);
    m.map("m3\\06_bridge");m.points({5,-50,-50});m.achievements({});
    return m;
}
int main(){
    assert(std::string(outcome_heading)=="KAPITEL · MINDESTENS 2 NÖTIG");
    assert(std::string(outcome_chapters[0])=="Wolga"&&std::string(outcome_chapters[1])=="Kaspische Wüste"&&std::string(outcome_chapters[2])=="Taiga");
    auto m=fixture();Snapshot s,s2;
    assert(capture(m,B,s)&&capture(m,B,s2)&&s==s2);
    auto v=model(s);assert(v.state==State::ready&&v.chapter=="Die Wolga"&&v.score==-95&&v.earned==5&&v.lost==100&&v.threshold==1&&v.impossible);
    assert(v.forecast_valid&&v.companions[0]==Companion::active&&v.forecast=="Noch 2 gute Kapitel-Ausgänge nötig");
    m.points({5});assert(capture(m,B,s2)&&!(s==s2));v=model(s2);assert(v.score==5&&!v.impossible);
    m.map("m3/08_desert");m.points({5,10});m.achievements({"d1"});assert(capture(m,B,s));v=model(s);assert(!v.score_ready&&!v.forecast_valid);
    m.points({1,1,-1});assert(capture(m,B,s));v=model(s);assert(v.score_ready&&v.threshold==70&&v.estimated&&v.score==1&&v.positive==1&&v.forecast=="Noch 1 guter Kapitel-Ausgang nötig");
    m.map("m3/12_valley");m.points({1,1});assert(capture(m,B,s)&&!model(s).score_ready);
    m.points({5,5,10,-5});m.achievements({"d1","d2"});assert(capture(m,B,s));v=model(s);assert(v.score==15&&v.threshold==16&&v.forecast_good&&v.positive==2&&v.forecast=="Gutes Ende voraussichtlich gesichert");
    m.map("m3/14_outro");m.achievements({"d1","d2","a3","all_good","full_band"});assert(capture(m,B,s));assert(model(s).forecast_good&&model(s).positive==3);
    m.achievements({"d1","d2","all_bad"});assert(capture(m,B,s)&&!model(s).forecast_valid&&model(s).forecast=="Kapitelstatus noch nicht auswertbar");
    m.map("dlc/unknown");assert(capture(m,B,s)&&model(s).state==State::other_map);
    m=fixture();m.achievements({"d2"});assert(capture(m,B,s)&&!model(s).forecast_valid);
    m=fixture();m.put<std::uint8_t>(B+achievement_signatures[0].rva,0xcc);assert(capture(m,B,s)&&!model(s).forecast_valid&&model(s).score==-95);
    m=fixture();m.put<std::uint16_t>(P+0x3668+10,99);assert(!capture(m,B,s));
    m=fixture();m.put<std::uint8_t>(G,0xcc);assert(!capture(m,B,s));
    m=fixture();m.put<std::uint8_t>(B+level_signatures[0].rva,0xcc);assert(!capture(m,B,s));
    m=fixture();m.put<std::uint8_t>(B+point_signatures[0].rva,0xcc);m.put<std::uint8_t>(B+point_signatures[1].rva,0xcc);assert(!capture(m,B,s));
    m=fixture();m.put<Addr>(B+0x1696ce0,0);assert(!capture(m,B,s));
    std::cout<<"M05 memory layout, signed ledger, spoiler-minimized chapter outcomes, rollback and rejection checks passed.\n";
}
