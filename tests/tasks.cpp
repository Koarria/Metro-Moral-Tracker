#include "task_graph.h"
#include "hint_state.h"
#include <cassert>
#include <iostream>
#include <map>
#include <cstring>
#include <algorithm>
using namespace tracker;
using namespace tracker::graph;
namespace fixture_data {
#include "graph_catalog.inc"
}
constexpr Addr B=0x140000000,G=0x29000000,VEC=0x29100000,START=0x2a000000,LINK=0x2b000000,BANK=0x25000000;
constexpr unsigned IDX=15;
struct Fake:Memory{
    std::map<Addr,std::uint8_t> data;
    std::vector<Addr> registry=std::vector<Addr>(table_size);
    Addr edge_next=LINK;std::uint32_t handle=0x02001000;
    bool read(Addr a,void* out,std::size_t n)override{
        if(a==B+table&&n==registry.size()*8){std::memcpy(out,registry.data(),n);return true;}
        if(a>=B+table&&a<B+table+registry.size()*8&&n==8&&(a-B-table)%8==0){
            std::memcpy(out,&registry[(a-B-table)/8],8);return true;
        }
        auto* p=static_cast<std::uint8_t*>(out);
        for(std::size_t i=0;i<n;++i){auto it=data.find(a+i);if(it==data.end())return false;p[i]=it->second;}
        return true;
    }
    void zero(Addr a,unsigned n){for(unsigned i=0;i<n;++i)data[a+i]=0;}
    template<class T> void put(Addr a,T v){auto* p=reinterpret_cast<const std::uint8_t*>(&v);for(std::size_t i=0;i<sizeof v;++i)data[a+i]=p[i];}
    void sig(const Signature& s){
        auto digit=[](char c){return c<='9'?c-'0':c-'a'+10;};
        for(std::size_t i=0;i<std::strlen(s.hex)/2;++i)put<std::uint8_t>(B+s.rva+i,std::uint8_t(digit(s.hex[2*i])*16+digit(s.hex[2*i+1])));
    }
    void codes(){
        for(auto& s:fixture_data::task_signatures)sig(s);
        for(auto& x:fixture_data::task_slots)put(B+x.vt+x.offset,B+x.rva);
        for(auto& c:fixture_data::extra_checks){for(auto& x:c.slots)put(B+x.vt+x.offset,B+x.rva);for(auto& s:c.sigs)sig(s);}
        put(B+sender+0x228,B+0x6cd1f0);put(B+0x13dcbd8+8,B+0x2c9380);
        sig({0x6cd480,"807e7802488d85c8010000488d565048894424200f94c34c8bc7448bcbe86e48f9ff"});
    }
    void name(Addr a,const std::string& n){
        auto h=handle;handle+=0x100;
        auto at=BANK+(h&0xffffff);put(B+0x1696410+16,BANK);
        put<std::uint32_t>(at+8,1);put<std::uint32_t>(at+12,0);put<std::uint16_t>(at+16,std::uint16_t(n.size()));
        put<std::uint8_t>(at+18,0);put<std::uint8_t>(at+19,2);
        for(std::size_t i=0;i<=n.size();++i)put<std::uint8_t>(at+20+i,std::uint8_t(n.c_str()[i]));
        put(a,h);
    }
    void vec(Addr a,Addr p,std::uint16_t n){put(a,p);put(a+8,n);put(a+10,n);}
    void edges(Addr a,Addr off,const Edges& e){
        vec(a+off,edge_next,std::uint16_t(e.size()));
        for(auto& [target,cb]:e){put(edge_next,target);put(edge_next+8,B+cb);edge_next+=16;}
    }
    void node(Addr a,Addr vt,unsigned idx=IDX){zero(a,0x100);put(a,B+vt);put<std::uint16_t>(a+0xc,std::uint16_t(idx));}
    void header(const std::vector<Addr>& nodes,Addr address=G,Addr vector=VEC,unsigned idx=IDX){
        zero(address,0x34);vec(address+8,vector,std::uint16_t(nodes.size()));put<std::uint8_t>(address+0x30,1);
        for(std::size_t i=0;i<nodes.size();++i)put(vector+i*8,nodes[i]);
        registry[idx]=address;
    }
};
Snapshot sample(std::string map,std::initializer_list<int> values){
    Snapshot s;s.player=START+0x700000;s.level=std::move(map);
    for(auto p:values)s.records.push_back({p,0});
    return s;
}
struct Desert {Fake m;Snapshot s;Addr cnt=0,saul_signal=0,saul_locker=0,help_signal=0,help_locker=0;};
Desert desert(){
    Desert d;auto& m=d.m;m.codes();
    std::vector<Addr> nodes;
    auto node=[&](Addr vt){auto a=START+nodes.size()*0x100;nodes.push_back(a);m.node(a,vt);return a;};
    auto h=node(hub);d.cnt=node(counter);auto add=node(0x1414f08),other=node(hub);
    m.edges(h,0x20,{{add,0xe763c},{d.cnt,0xab568}});m.put<std::int32_t>(add+0x38,1);
    for(auto& [name,key]:fixture_data::bonus_signals){
        auto r=node(signal),l=node(locker),de=node(delay);m.name(r+0x80,name);
        bool done=key.first=="saul";m.put<std::uint8_t>(r+0x30,done?0:1);m.put<std::uint32_t>(l+0x34,done?3:2);
        m.put<std::uint8_t>(de+0x48,std::uint8_t(key.second));
        m.edges(r,0x20,{{l,0xa0770}});m.edges(l,0x20,{{r,0xab524},{de,0xa0a50},{other,0x25708c}});m.edges(de,0x30,{{h,0x25708c}});
        if(key.first=="saul"){d.saul_signal=r;d.saul_locker=l;}
        if(key.first=="slave_help"){d.help_signal=r;d.help_locker=l;}
    }
    auto failure_hub=node(hub),send=node(sender);
    m.name(send+0x50,"bad_karma_track");m.edges(failure_hub,0x20,{{send,0xab5a4}});
    m.sig({0xab5a4,"488b01ffa028020000"});
    for(auto& [name,key]:fixture_data::fail_signals){
        auto r=node(signal),l=node(locker);m.name(r+0x80,name);
        bool done=key=="canyon_failure";
        m.put<std::uint8_t>(r+0x30,done?0:1);m.put<std::uint32_t>(l+0x34,done?3:2);
        m.edges(r,0x20,{{l,0xa0770}});m.edges(l,0x20,{{r,0xab524},{failure_hub,0x25708c}});
    }
    auto r=node(signal),de=node(delay),minus=node(0x1414f08);
    m.name(r+0x80,"_glob_slave_killed_by_player");m.put<std::uint8_t>(r+0x30,1);m.put<std::uint8_t>(de+0x48,5);
    m.put<std::int32_t>(minus+0x38,-1);m.edges(r,0x20,{{failure_hub,0x25708c},{de,0xa0a50}});
    m.edges(de,0x20,{{d.cnt,0xab524}});m.edges(de,0x30,{{minus,0xe763c}});
    m.put(B+counter+0x238,B+0xa0350);m.put(B+delay+0x230,B+0x2c96fc);
    m.sig({0xa0350,"8b41103d0100008075038b4114ffc080791800894110"});
    m.sig({0x2c9829,"488d4b20e88e1e360083c7ff75f2"});
    while(nodes.size()<87)node(hub);
    m.header(nodes);m.put<std::int32_t>(d.cnt+0x10,70);m.put<std::int32_t>(d.cnt+0x14,70);
    m.put<std::uint8_t>(d.cnt+0x18,1);m.put<std::int32_t>(d.cnt+0x40,0);
    d.s=sample("m3/08_desert",{1,1,1,1,1,-1,-1,-1,-1,-1});
    return d;
}
Addr node_vt(Kind k){
    const Addr a[]={0x13cbd88,0x141b660,0x115a028,signal,sender,0x13dcbd8,locker,0x13d6e98,0x1407fb0,0x115f1b0,0x115bb08};
    return a[static_cast<unsigned>(k)];
}
Fake wolf(){
    auto& specs0=fixture_data::taiga_specs;
    auto& spec=*std::find_if(specs0.begin(),specs0.end(),[](auto& s){return s.id==0xa212c1;});
    Fake m;m.codes();std::vector<Addr> nodes;
    for(int i=0;i<spec.count;++i)nodes.push_back(START+Addr(i)*0x100);
    auto name=[&](int i,Kind k,const char* n){m.node(nodes[i],node_vt(k));m.name(nodes[i]+(k==Kind::receiver?0x80:0x50),n);};
    for(auto& a:spec.main.anchors)name(a.pos,a.kind,a.name);
    for(auto& w:spec.main.watches){
        if(*w.name)name(w.pos,w.kind,w.name);
        else{m.node(nodes[w.pos],node_vt(w.kind));m.put<std::uint32_t>(nodes[w.pos]+0x34,w.flags);}
    }
    m.header(nodes);return m;
}
Node val(int pos,Kind kind,Field field0,int value){
    Node n{};n.pos=pos;n.kind=kind;
    switch(field0){case Field::flags:n.flags=value;break;case Field::selected:n.selected=value;break;
    case Field::current:n.current=value;break;case Field::completed:n.completed=value;break;default:break;}return n;
}
int main(){
    assert(tasks_for("m3\\06_bridge").size()==15&&tasks_for("m3/08_desert").size()==13&&tasks_for("m3/12_valley").size()==19);
    auto d=desert();TaskReader reader;
    auto g=inspect_caspian(d.m,B,IDX,G);assert(g&&g->negative_route&&g->failures.count("canyon_failure"));
    auto r=reader.update(d.m,B,d.s,0);assert(!r.valid);
    r=reader.update(d.m,B,d.s,700);assert(r.valid&&r.counter_verified&&r.marks.at("saul").mark==Mark::done);
    assert(r.marks.at("slave_death").points==std::vector<int>{-5}&&r.marks.at("canyon_failure").mark==Mark::failed);
    assert(r.unattributed_loss==0&&!r.marks.count("slave_help"));
    // Same +5, changed task identity. No stale state or denomination guessing.
    d.m.put<std::uint8_t>(d.saul_signal+0x30,1);d.m.put<std::uint32_t>(d.saul_locker+0x34,2);
    d.m.put<std::uint8_t>(d.help_signal+0x30,0);d.m.put<std::uint32_t>(d.help_locker+0x34,3);
    assert(!reader.update(d.m,B,d.s,1400).valid);
    r=reader.update(d.m,B,d.s,2100);assert(r.valid&&r.marks.count("slave_help")&&!r.marks.count("saul"));
    d.m.put<std::int32_t>(d.cnt+0x10,69);assert(!reader.update(d.m,B,d.s,2800).valid);
    d.m.registry[IDX]=0;assert(!reader.update(d.m,B,d.s,5000).valid);
    // Wolf rescue: real static graph fingerprint and independent ledger.
    auto m=wolf();auto s=sample("m3/12_valley",{10});
    m.put<std::uint32_t>(START+218*0x100+0x34,435);m.put<std::uint32_t>(START+39*0x100+0x34,435);
    reader.reset();assert(!reader.update(m,B,s,0).valid);
    r=reader.update(m,B,s,700);assert(r.valid&&r.marks.at("wolf").mark==Mark::done);
    m.put<std::uint32_t>(START+337*0x100+0x34,435);s.records={{-5,0}};
    assert(!reader.update(m,B,s,1400).valid);
    r=reader.update(m,B,s,2100);assert(r.valid&&!r.marks.count("wolf")&&r.marks.at("wolf_harm").mark==Mark::deduction);
    m.registry[IDX]=0;assert(!reader.update(m,B,s,2800).valid);
    // Confirm two different -50 rows only if the ledger has both entries.
    using K=Kind;using F=Field;
    std::vector<Observed> volga={{0x1aae387,0x100000,1,473,{val(69,K::objective,F::completed,1)}},
          {0x96ac9a,0x200000,2,54,{val(42,K::counter,F::current,0)}}};
    s=sample("m3/06_bridge",{-50,-50});
    r=regional_marks(s,volga);assert(r.marks.count("surr_other")&&r.marks.count("bad_church")&&r.unattributed_loss==0);
    s.records.pop_back();r=regional_marks(s,volga);assert(r.marks.empty()&&r.unattributed_loss==50);
    // Two alternative camp weights cannot overallocate the same points.
    std::vector<Observed> camp={{0xd6074,0x100000,1,2935,{val(8,K::locker_base,F::flags,7),val(53,K::locker,F::flags,5),val(56,K::locker,F::flags,4)}},
        {0x1ab5e5,0x200000,2,5216,{val(9,K::locker_base,F::flags,7),val(101,K::locker,F::flags,5),val(188,K::locker,F::flags,4)}}};
    s=sample("m3/12_valley",{5,10});r=regional_marks(s,camp);assert(r.marks.at("camp_1").points.size()==2&&r.marks.at("camp_2").points.size()==2);
    s.records.pop_back();r=regional_marks(s,camp);assert(r.marks.at("camp_1").mark==Mark::unclear);
    hud::Hints hints;hints.update("m3/06_bridge",42,true);assert(!hints.visible);
    hints.toggle();assert(hints.visible);
    hints.update("m3/06_bridge",42,true);assert(hints.visible);
    hints.update("m3/12_valley",42,true);assert(!hints.visible);
    hints.toggle();hints.update("",0,false);assert(!hints.visible&&!hints.available);
    std::cout<<"M05 catalog, registered graph validation, task/debit matching, rollback, attribution and spoiler visibility passed.\n";
}
