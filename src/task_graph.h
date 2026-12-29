#pragma once
#include "tasks.h"
#include <set>
#include <tuple>
#include <cstring>
namespace tracker::graph {
constexpr Addr table=0x15be0f0;
constexpr unsigned table_size=0xffff;
constexpr Addr signal=0x115e1a8,locker=0x115f740,delay=0x13dce08,hub=0x13dc9b0,counter=0x115b438,sender=0x117f368;
constexpr int unknown=-2147483648;
using Bytes=std::vector<std::uint8_t>;
template<class T> T at(const Bytes& b,std::size_t n=0){T v{};if(n<=b.size()&&sizeof(T)<=b.size()-n)std::memcpy(&v,b.data()+n,sizeof v);return v;}
bool ptr(Addr);
bool read(Memory&,Addr,void*,std::size_t);
Bytes bytes(Memory&,Addr,std::size_t);
Addr pointer(Memory&,Addr);
bool code_ok(Memory&,Addr);
enum class Kind {selector,objective,counter,receiver,sender,locker,locker_base,and2,player_trigger,startgame,select2};
enum class Field {flags,selected,completed,enabled,current,a,b,automatic,mode};
struct Anchor {int pos;Kind kind;const char* name;};
struct Watch {int pos;Kind kind;const char* name;int flags,choices,initial,automatic,mode,receiver;bool fanout;};
struct Target {int pos;Addr callback,offset;};
struct Route {int source;Addr offset;bool exact;std::vector<Target> targets;};
struct Group {std::vector<Anchor> anchors;std::vector<Watch> watches;std::vector<Route> routes;};
struct Spec {Addr id;int count;Group main;std::vector<Group> optional;};
struct Slots {Addr vt,offset,rva;};
struct Check {Kind kind;std::vector<Slots> slots;std::vector<Signature> sigs;};
const std::vector<Spec>& specs(const std::string&);
struct Node {int pos;Kind kind;int flags=unknown,selected=unknown,completed=unknown,enabled=unknown,current=unknown,a=unknown,b=unknown,automatic=unknown,mode=unknown,initial=unknown;
    std::string name;
    bool operator==(const Node& o)const{return std::tie(pos,kind,flags,selected,completed,enabled,current,a,b,automatic,mode,initial,name)==std::tie(o.pos,o.kind,o.flags,o.selected,o.completed,o.enabled,o.current,o.a,o.b,o.automatic,o.mode,o.initial,o.name);}
};
struct Observed {Addr id,address;unsigned index;int count;std::vector<Node> nodes;
    bool operator==(const Observed& o)const{return id==o.id&&address==o.address&&index==o.index&&count==o.count&&nodes==o.nodes;}
};
using Edge=std::pair<Addr,Addr>;
using Edges=std::vector<Edge>;
struct Header {Bytes raw;std::vector<Addr> nodes;bool operator==(const Header& o)const{return raw==o.raw&&nodes==o.nodes;}};
std::optional<Header> header(Memory&,Addr,unsigned,Addr,int expected);
Bytes member(Memory&,Addr,Addr,unsigned,Addr,std::size_t);
std::optional<Edges> links(Memory&,Addr,Addr,Addr);
std::optional<Observed> inspect(Memory&,Addr,unsigned,Addr,const Spec&);
int field(const std::vector<Observed>&,Addr,int,Kind,Field);
TaskResult regional_marks(const Snapshot&,const std::vector<Observed>&);
struct Caspian {
    Addr address=0;unsigned index=0;int remaining=0;std::map<std::string,int> positive;
    std::set<std::string> failures;bool negative_route=false;
    bool operator==(const Caspian& o)const{return address==o.address&&index==o.index&&remaining==o.remaining&&positive==o.positive&&failures==o.failures&&negative_route==o.negative_route;}
};
std::optional<Caspian> inspect_caspian(Memory&,Addr,unsigned,Addr);
TaskResult caspian_marks(const Snapshot&,const Caspian&);
}
