#include "task_graph.h"
#include <algorithm>
#include <cctype>
#include <functional>
namespace tracker {
namespace {
#include "task_catalog.inc"
constexpr const char* volga="m3/06_bridge";
constexpr const char* caspian="m3/08_desert";
constexpr const char* taiga="m3/12_valley";
int loss(const Snapshot& s){int n=0;for(auto& r:s.records)if(r.points<0)n-=r.points;return n;}
}
std::string normalize_level(std::string s){
    for(auto& c:s)c=c=='\\'?'/':char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
const std::vector<Task>& tasks_for(const std::string& raw){
    static const std::vector<Task> empty;
    auto s=normalize_level(raw);
    return s==volga?volga_tasks:s==caspian?caspian_tasks:s==taiga?taiga_tasks:empty;
}
namespace graph {
TaskResult regional_marks(const Snapshot& s,const std::vector<Observed>& rows){
    TaskResult out;out.unattributed_loss=loss(s);
    auto region=normalize_level(s.level);
    if(rows.empty()||(region!=volga&&region!=taiga))return out;
    using K=Kind;using F=Field;
    auto f=[&](Addr graph,int pos,K kind=K::locker,F prop=F::flags){return field(rows,graph,pos,kind,prop);};
    auto obj=[&](int pos){return f(0x1aae387,pos,K::objective,F::completed);};
    auto sel=[&](Addr graph,int pos){return f(graph,pos,K::selector,F::selected);};
    auto cur=[&](Addr graph,int pos){return f(graph,pos,K::counter,F::current);};
    auto on=[&](Addr graph,int pos){return f(graph,pos,K::receiver,F::enabled);};
    auto known=[](int x){return x!=unknown;};
    std::map<std::string,int> positive,negative;
    std::map<std::string,std::vector<int>> variants;
    std::set<std::string> observations;
    auto put=[&](const char* key,int pts){if(pts)positive[key]=pts;};
    auto bad=[&](const char* key,int pts,bool happened){if(happened)negative[key]=pts;};
    if(region==volga){
        int a=sel(0x1a785eb,45),b=sel(0xae250c,30),good=obj(51),neutral=obj(59),bad_ch=obj(69);
        if(bad_ch!=1&&b!=1&&!(good==1&&neutral==1)){
            int v=a==1&&b==0&&neutral!=1?10:a==2&&b==2&&good!=1?5:0;
            if(known(a)&&known(b))put("church",v);
            if(!v){
                if(good==1&&neutral==0&&bad_ch==0&&b!=2)put("church",10);
                else if(good==0&&neutral==1&&bad_ch==0&&a!=1)put("church",5);
            }
        }
        int first=f(0xa6f2a7,6,K::select2,F::selected),second=f(0xa6f2a7,104,K::select2,F::selected);
        auto auto1=f(0xa6f2a7,6,K::select2,F::automatic),auto2=f(0xa6f2a7,104,K::select2,F::automatic);
        int early=f(0x90fde1,320),late=f(0x90fde1,322),ordinary=f(0x90fde1,318);
        if(first==0&&second==1&&auto1==0&&auto2==0&&early==3&&late==3&&ordinary==2){
            if(positive.count("church")||good==1||neutral==1||bad_ch==1||a==1||b==1||b==2)positive.erase("church");
            else put("church_extra",5);
        }
        bool absent=std::none_of(rows.begin(),rows.end(),[](auto& r){return r.id==0xa6f2a7;});
        if(absent&&early==3&&late==3&&ordinary==2&&good==0&&neutral==0&&bad_ch==0&&a==2&&b==0&&
           on(0x90fde1,258)==0&&on(0x90fde1,259)==0&&obj(6)==1)put("church_extra",5);
        put("tug",f(0x96ac9a,24)==4?10:0);
        put("farm",f(0x1aa05d2,18)==6||obj(63)==1?5:0);
        put("tower",f(0x1aa05d2,50)==4||obj(61)==1?5:0);
        int n=f(0x96ac9a,43);
        if(n==4)put("bridge",5);
        else if(n==5&&obj(55)==1)put("bridge",10);
        bad("bad_church",-50,bad_ch==1||b==1);
        bad("bad_tug",-50,obj(75)==1);
        bad("bad_bridge",-50,obj(67)==1||(f(0x96ac9a,41,K::locker_base)==7&&on(0x96ac9a,9)==0));
        bad("tower_death",-50,obj(71)==1);
        bad("farm_death",-50,obj(73)==1||f(0xd7f4b4,41,K::locker_base)==3);
        for(auto pair:std::vector<std::pair<const char*,int>>{{"civil_kill",33},{"surr_bandit",39},{"surr_other",42}}){
            int x=cur(0x96ac9a,pair.second);bad(pair.first,-50,known(x)&&x<=0);
        }
    }else{
        // P09 verified independent wolf-rescue gate and two negative guards.
        if(f(0xa212c1,218)==3&&f(0xa212c1,39,K::locker_base)==3&&
           f(0xa212c1,184,K::locker_base)==2&&f(0xa212c1,337,K::locker_base)==2)put("wolf",10);
        struct Camp{const char* key;Addr graph;int exit,gate,neutral;};
        const Camp camps[]={{"camp_1",0xd6074,8,53,56},{"camp_2",0x1ab5e5,9,101,188},{"swamp",0xe549b3,8,60,114}};
        for(auto c:camps){
            int passed=f(c.graph,c.exit,K::locker_base),stealth=f(c.graph,c.gate),neutral=f(c.graph,c.neutral);
            if(passed==7){
                observations.insert(c.key);
                if(stealth==4)put(c.key,10);
                else if(stealth==5&&neutral==4)variants[c.key]={5,10};
            }
        }
        int a=f(0x3e0d67,114,K::and2,F::a),b=f(0x3e0d67,114,K::and2,F::b),aut=f(0x3e0d67,114,K::and2,F::automatic);
        int lock=f(0x3e0d67,105,K::locker_base),gate=f(0x3e0d67,112);
        if(a==1&&b==1&&aut==1&&lock==6&&gate==5)put("trap",5);
        int saved=sel(0xbaa9ae,57),remaining=cur(0xb08fd0,100);
        if(saved==1){
            put("bandit_rescue",10);
            if(known(remaining)&&remaining<=0&&f(0xb08fd0,127)==3)put("bandit_extra",5);
        }
        struct Neg{const char* key;Addr graph;int pos,initial;};
        const Neg negs[]={{"wolf_harm",0xa212c1,337,2},{"gardener_death",0xff71d,45,6},{"fisher_death",0x4bc961,28,6},{"admiral_death",0xcf27be,442,2}};
        for(auto n:negs)bad(n.key,-5,f(n.graph,n.pos,K::locker_base)==(n.initial|1));
        bad("trap_harm",-5,lock==7&&gate==4);
        bad("alchemist_death",-5,f(0x3c0589,81)==3&&f(0x3c0589,107,K::locker_base)==10);
        bad("punished_death",-5,f(0x11c144f,5,K::player_trigger,F::enabled)==0&&
            f(0x11c144f,8,K::player_trigger,F::enabled)==0&&f(0x11c144f,13,K::startgame,F::enabled)==0&&
            f(0x11c144f,13,K::startgame,F::mode)==0&&f(0x11c144f,15,K::locker_base)==4);
        int surrender=f(0x1ab5e5,200);
        bad("surrender",-5,surrender==2);if(surrender==2)observations.insert("surrender");
        if(f(0x1046022,218)==5&&(f(0x1046022,206)==6||f(0x1046022,206)==7))observations.insert("forest_death");
        bad("prisoner_death",-5,on(0xbaa9ae,252)==0);
    }
    out.valid=true;
    std::map<int,int> available,required,debits;
    for(auto& r:s.records)++available[r.points];
    for(auto& x:positive)++required[x.second];
    for(auto& x:negative)++debits[x.second];
    // Enumerate the at most 3 alternative camp awards jointly, not by first match.
    std::vector<std::pair<std::string,std::vector<int>>> items(variants.begin(),variants.end());
    std::vector<std::set<int>> options(items.size());std::vector<int> assignment;
    auto used=required;
    std::function<void(std::size_t)> visit=[&](std::size_t i){
        if(i==items.size()){
            for(std::size_t j=0;j<i;++j)options[j].insert(assignment[j]);
            return;
        }
        for(int p:items[i].second)if(used[p]<available[p]){
            ++used[p];assignment.push_back(p);visit(i+1);assignment.pop_back();--used[p];
        }
    };
    bool fits=true;for(auto x:required)fits&=x.second<=available[x.first];
    if(fits)visit(0);
    std::set<int> contested;
    bool complete=std::all_of(options.begin(),options.end(),[](auto& o){return !o.empty();});
    if(!complete)for(auto& x:items)contested.insert(x.second.begin(),x.second.end());
    for(auto& [key,pts]:positive){
        // Wolf rule lives independently; when two +10 candidates compete, withhold
        // all ambiguous tasks, apart from the independently validated wolf.
        bool wolf=key=="wolf"&&available[pts]>0;
        if(!wolf&&(required[pts]>available[pts]||contested.count(pts)))continue;
        bool confirmed=wolf||key=="church_extra"||key=="tower"||(key=="church"&&pts==5)||(key=="camp_1"&&pts==10);
        if(key=="wolf"&&!wolf)continue;
        out.marks[key]={confirmed?Mark::done:Mark::likely,{pts},1,false};
    }
    if(complete)for(std::size_t i=0;i<items.size();++i)
        out.marks[items[i].first]={Mark::likely,std::vector<int>(options[i].begin(),options[i].end()),1,false};
    for(auto& [key,pts]:negative)if(debits[pts]<=available[pts]){
        out.marks[key]={key=="wolf_harm"?Mark::deduction:Mark::likely_deduction,{pts},1,key=="surrender"};
        out.unattributed_loss+=pts;
    }
    for(auto& key:observations)if(!out.marks.count(key))out.marks[key]={Mark::unclear,{},1,false};
    return out;
}
TaskResult caspian_marks(const Snapshot& s,const Caspian& g){
    TaskResult out;out.unattributed_loss=loss(s);int score=0,earned=0,locked=0;
    for(auto r:s.records){score+=r.points;if(r.points>0)earned+=r.points;}
    for(auto& p:g.positive)locked+=p.second;
    if(normalize_level(s.level)!=caspian||locked!=earned||g.remaining!=70-score)return out;
    out.valid=out.counter_verified=true;
    for(auto& [key,pts]:g.positive)out.marks[key]={Mark::done,{pts},1,false};
    for(auto& key:g.failures)if(!out.marks.count(key))out.marks[key]={Mark::failed,{},1,false};
    bool pulses=true;for(auto& r:s.records)if(r.points<0&&r.points!=-1)pulses=false;
    if(g.negative_route&&pulses&&out.unattributed_loss>0&&out.unattributed_loss%5==0){
        out.marks["slave_death"]={Mark::likely_deduction,{-out.unattributed_loss},out.unattributed_loss/5,false};
        out.unattributed_loss=0;
    }
    return out;
}
}
struct TaskReader::Impl{
    std::string key;
    Addr player=0;
    std::uint64_t next_search=0;
    std::map<Addr,std::pair<unsigned,Addr>> locators;
    std::optional<Snapshot> previous;
    std::vector<graph::Observed> prior_regional;
    std::optional<graph::Caspian> prior_caspian;
};
TaskReader::TaskReader():p(std::make_unique<Impl>()){}
TaskReader::~TaskReader()=default;
void TaskReader::reset(){*p=Impl{};}
TaskResult TaskReader::update(Memory& m,Addr b,const Snapshot& s,std::uint64_t now){
    using namespace graph;
    TaskResult empty;empty.unattributed_loss=loss(s);
    auto key=normalize_level(s.level);
    if(key!=p->key||p->player!=s.player){reset();p->key=key;p->player=s.player;}
    if(tasks_for(key).empty()||!s.player||!code_ok(m,b)){reset();return empty;}
    bool is_caspian=key==caspian;
    if(!is_caspian&&
       (pointer(m,b+sender+0x228)!=b+0x6cd1f0||pointer(m,b+0x13dcbd8+8)!=b+0x2c9380||
        !verify(m,b,{0x6cd480,"807e7802488d85c8010000488d565048894424200f94c34c8bc7448bcbe86e48f9ff"}))){
        reset();return empty;
    }
    auto& catalog=specs(key);
    if(now>=p->next_search){
        p->next_search=now+15000;p->locators.clear();
        // Only the engine's graph registry; no process-wide scanning.
        auto registry=bytes(m,b+table,table_size*8);
        if(registry.size()!=table_size*8){p->previous.reset();return empty;}
        std::map<Addr,std::vector<std::pair<unsigned,Addr>>> hits;
        std::map<int,std::vector<const Spec*>> by_count;
        for(auto& sp:catalog)by_count[sp.count].push_back(&sp);
        for(unsigned i=0;i<table_size;++i){
            auto a=at<Addr>(registry,std::size_t(i)*8);if(!ptr(a))continue;
            auto h=bytes(m,a,0x34);if(h.empty()||h[0x30]<1||h[0x30]>3)continue;
            int n=at<std::uint16_t>(h,0x12);
            if(is_caspian){
                if(n==87&&inspect_caspian(m,b,i,a))hits[0].emplace_back(i,a);
            }else{
                auto it=by_count.find(n);
                if(it!=by_count.end())for(auto sp:it->second)if(inspect(m,b,i,a,*sp))hits[sp->id].emplace_back(i,a);
            }
        }
        for(auto& [id,vec]:hits)if(vec.size()==1)p->locators[id]=vec[0];
    }
    auto settled=p->previous&&*p->previous==s;
    p->previous=s;
    if(is_caspian){
        auto it=p->locators.find(0);if(it==p->locators.end()){p->prior_caspian.reset();return empty;}
        auto g=inspect_caspian(m,b,it->second.first,it->second.second);
        if(!g){p->locators.erase(it);p->next_search=now+2000;p->prior_caspian.reset();return empty;}
        auto result=caspian_marks(s,*g);
        bool same=settled&&p->prior_caspian&&*p->prior_caspian==*g;
        p->prior_caspian=g;
        if(!result.valid){p->prior_caspian.reset();if(now+2000<p->next_search)p->next_search=now+2000;return empty;}
        return same?result:empty;
    }
    std::vector<Observed> current;
    for(auto& sp:catalog){
        auto it=p->locators.find(sp.id);if(it==p->locators.end())continue;
        auto found=inspect(m,b,it->second.first,it->second.second,sp);
        if(found)current.push_back(std::move(*found));
        else {p->locators.erase(it);p->next_search=std::min(p->next_search,now+2000);}
    }
    bool same=settled&&current==p->prior_regional;
    p->prior_regional=current;
    return same?regional_marks(s,current):empty;
}
}
