#include "tracker_core.h"
#include <algorithm>
#include <cstring>
#include <optional>
#include <cctype>
namespace tracker {
#include "tracker_signatures.inc"
namespace {
constexpr Addr root_rva=0x1696ce0,pool_rva=0x1696410,ach_rva=0x1696cd0;
bool ptr(Addr a){return a>=0x10000&&a<0x800000000000ULL;}
bool read(Memory& m,Addr a,void* out,std::size_t n){return n==0||(ptr(a)&&n<=0x800000000000ULL-a&&m.read(a,out,n));}
template<class T> T get(Memory& m,Addr a){T v{};return read(m,a,&v,sizeof v)?v:T{};}
template<class T> T at(const std::uint8_t* p){T v{};std::memcpy(&v,p,sizeof v);return v;}
bool rdata(Addr a,Addr b){return a>=b+0x1046000&&a<b+0x1598d78;}
Addr player(Memory& m,Addr b) {
    auto root=get<Addr>(m,b+root_rva);
    if(!ptr(root))return 0;
    auto rcx=get<Addr>(m,root+0x28);
    if(!ptr(rcx))return 0;
    auto vt=get<Addr>(m,rcx);
    if(!rdata(vt,b))return 0;
    auto pc=get<Addr>(m,vt+0x860);
    Addr rax=0;std::array<Addr,16> seen{};
    for(unsigned i=0;i<seen.size();++i){
        if(pc<b+0x1000||pc>=b+0x104547c||std::find(seen.begin(),seen.begin()+i,pc)!=seen.begin()+i)return 0;
        seen[i]=pc;std::uint8_t x[16]{};
        auto n=std::min<Addr>(sizeof x,b+0x104547c-pc);
        if(!read(m,pc,x,std::size_t(n)))return 0;
        if(x[0]==0xc3)return ptr(rax)&&rdata(get<Addr>(m,rax),b)?rax:0;
        if(x[0]==0xe9&&n>=5){pc+=5+std::int64_t(at<std::int32_t>(x+1));continue;}
        if(x[0]==0xeb&&n>=2){pc+=2+std::int64_t(at<std::int8_t>(x+1));continue;}
        unsigned len=0;
        if(n>=3&&x[0]==0x48&&((x[1]==0x8b&&x[2]==0xc1)||(x[1]==0x89&&x[2]==0xc8))){rax=rcx;len=3;}
        else if(n>=2&&(x[0]==0x33||x[0]==0x31)&&x[1]==0xc0){rax=0;len=2;}
        else if(n>=3&&x[0]==0x48&&(x[1]==0x8b||x[1]==0x8d)&&
                (x[2]==1||x[2]==0x41||x[2]==0x81||x[2]==0||x[2]==0x40||x[2]==0x80)){
            Addr src=(x[2]&7)==1?rcx:rax;
            if(!ptr(src))return 0;
            std::int64_t d=0;len=3;
            if((x[2]&0xc0)==0x40){if(n<4)return 0;d=at<std::int8_t>(x+3);len=4;}
            if((x[2]&0xc0)==0x80){if(n<7)return 0;d=at<std::int32_t>(x+3);len=7;}
            Addr loc=src+d;if(!ptr(loc))return 0;
            rax=x[1]==0x8b?get<Addr>(m,loc):loc;
        }else if(n>=4&&x[0]==0x48&&(x[1]==0x83||x[1]==0x81)&&(x[2]==0xc1||x[2]==0xe9)){
            len=x[1]==0x83?4:7;if(n<len)return 0;
            std::int64_t d=len==4?at<std::int8_t>(x+3):at<std::int32_t>(x+3);
            rcx+=x[2]==0xc1?d:-d;
        }else if(x[0]==0x90)len=1;
        else if(n>=4&&x[0]==0xf3&&x[1]==0x0f&&x[2]==0x1e&&x[3]==0xfa)len=4;
        else return 0;
        pc+=len;
    }
    return 0;
}
std::optional<std::string> string_at(Memory& m,Addr b,std::uint32_t h){
    if(!h)return std::string{};
    auto bank=h>>24,off=h&0xffffff;
    auto slot=b+pool_rva+bank*8;
    auto addr=get<Addr>(m,slot);
    if(!ptr(addr)||off>0xffffff-0x14)return {};
    auto a=addr+off;std::uint8_t header[12]{},confirm[8]{};
    if(!read(m,a+8,header,12))return {};
    auto refs=at<std::uint32_t>(header);auto len=at<std::uint16_t>(header+8);
    if(!refs||refs>=0x80000000u||len>4096||header[11]!=bank||off+0x14+len>=0x1000000)return {};
    std::string s(len+1,'\0');
    if(!read(m,a+0x14,s.data(),s.size())||s.back()!=0||
       !read(m,a+12,confirm,8)||std::memcmp(confirm,header+4,8)||get<Addr>(m,slot)!=addr)return {};
    s.pop_back();
    // Only the ASCII identifiers used for maps and achievement IDs matter.
    for(unsigned char c:s)if(c<32||c>126)return {};
    return s;
}
std::optional<std::string> level(Memory& m,Addr b){
    auto r=get<Addr>(m,b+root_rva);if(!ptr(r))return {};
    auto h=get<std::uint32_t>(m,r+0xf8);if(!h)return {};
    auto s=string_at(m,b,h);
    if(!s||s->empty()||s->size()>1024||get<Addr>(m,b+root_rva)!=r||get<std::uint32_t>(m,r+0xf8)!=h)return {};
    return s;
}
bool vector_read(Memory& m,Addr a,unsigned stride,Addr& p,std::vector<std::uint8_t>& raw){
    std::uint8_t h[12]{},h2[12]{};
    if(!read(m,a,h,12))return false;
    p=at<Addr>(h);auto cap=at<std::uint16_t>(h+8),count=at<std::uint16_t>(h+10);
    if(count>cap||cap>8192||(cap&&!ptr(p)))return false;
    raw.resize(std::size_t(count)*stride);
    std::vector<std::uint8_t> again(raw.size());
    return read(m,p,raw.data(),raw.size())&&read(m,a,h2,12)&&!std::memcmp(h,h2,12)&&
           read(m,p,again.data(),again.size())&&again==raw;
}
void achievements(Memory& m,Addr b,Snapshot& s){
    for(auto& sig:achievement_signatures)if(!verify(m,b,sig))return;
    auto root=get<Addr>(m,b+ach_rva);if(!ptr(root))return;
    auto mgr=get<Addr>(m,root+0x28);if(!ptr(mgr))return;
    auto address=mgr+0x38;
    if(!vector_read(m,address,12,s.achievement_ptr,s.achievement_raw))return;
    const char* names[]={"d1","d2","a3","all_good","all_bad","full_band"};
    bool missing=false;std::array<Presence,6> markers{};
    for(std::size_t i=0;i<s.achievement_raw.size();i+=12){
        auto name=string_at(m,b,at<std::uint32_t>(s.achievement_raw.data()+i));
        if(!name||name->empty()){missing=true;continue;}
        for(unsigned j=0;j<6;++j)if(*name==names[j])markers[j]=Presence::present;
    }
    Addr p2=0;std::vector<std::uint8_t> raw2;
    if(!vector_read(m,address,12,p2,raw2)||p2!=s.achievement_ptr||raw2!=s.achievement_raw||
       get<Addr>(m,b+ach_rva)!=root||get<Addr>(m,root+0x28)!=mgr)return;
    for(auto& v:markers)if(v!=Presence::present&&!missing)v=Presence::absent;
    s.markers=markers;s.achievements_valid=true;
}
constexpr const char* keys[]={"m3/01_dead_moscow","m3/05_winter","m3/06_bridge","m3/06_spring","m3/07_yamantau","m3/08_desert","m3/08_summer","m3/12_valley","m3/12_autumn","m3/13_deadcity","m3/14_outro"};
constexpr const char* names[]={"Moskau","Winter","Die Wolga","Frühling","Yamantau","Die Kaspische Wüste","Sommer","Die Taiga","Herbst","Die tote Stadt","Finale"};
}
std::optional<std::string> task_string(Memory& m,Addr b,std::uint32_t h){return string_at(m,b,h);}
bool verify(Memory& m,Addr b,const Signature& sig){
    auto digit=[](char c){return c<='9'?c-'0':c-'a'+10;};
    std::uint8_t bytes[64]{};auto n=std::strlen(sig.hex)/2;
    if(n>sizeof bytes||!read(m,b+sig.rva,bytes,n))return false;
    for(std::size_t i=0;i<n;++i)if(bytes[i]!=digit(sig.hex[2*i])*16+digit(sig.hex[2*i+1]))return false;
    return true;
}
bool Snapshot::operator==(const Snapshot& r) const{
    return player==r.player&&point_ptr==r.point_ptr&&level==r.level&&records==r.records&&
        achievement_ptr==r.achievement_ptr&&achievement_raw==r.achievement_raw&&markers==r.markers&&achievements_valid==r.achievements_valid;
}
bool capture(Memory& m,Addr b,Snapshot& result){
    bool hits[8]{};for(unsigned i=0;i<8;++i)hits[i]=verify(m,b,point_signatures[i]);
    if(!(hits[0]||hits[1])||!(hits[2]||hits[4])||!hits[3]||!hits[6]||!hits[7])return false;
    for(auto& sig:level_signatures)if(!verify(m,b,sig))return false;
    auto map=level(m,b);if(!map)return false;
    Snapshot s;s.level=*map;s.player=player(m,b);if(!s.player)return false;
    std::vector<std::uint8_t> raw;
    if(!vector_read(m,s.player+0x3668,8,s.point_ptr,raw))return false;
    for(std::size_t i=0;i<raw.size();i+=8){
        auto value=at<std::int32_t>(raw.data()+i);
        if(value<-100000||value>100000)return false;
        s.records.push_back({value,at<std::uint32_t>(raw.data()+i+4)});
    }
    achievements(m,b,s);
    if(player(m,b)!=s.player||level(m,b)!=map)return false;
    result=std::move(s);return true;
}
View model(const Snapshot& s){
    View v;std::string key=s.level;
    for(char& c:key)c=c=='\\'?'/':char(std::tolower(static_cast<unsigned char>(c)));
    int pos=-1;for(int i=0;i<11;++i)if(key==keys[i])pos=i;
    if(pos<0){v.state=State::other_map;return v;}
    v.state=State::ready;v.chapter=names[pos];v.level=key;v.player=s.player;
    v.threshold=pos==2?1:pos==5?70:pos==7?16:0;
    v.estimated=pos==5;v.score_ready=true;
    if(!s.records.empty()&&v.threshold){
        bool old=std::all_of(s.records.begin(),s.records.end(),[&](const Record& r){
            return pos==5?(r.points==-50||r.points==-5||r.points==5||r.points==10):
                (r.points==1||r.points==-1);
        });
        if(old)v.score_ready=false;
    }
    bool minus50=false;
    for(auto& r:s.records){v.score+=r.points;if(r.points>0)v.earned+=r.points;else v.lost-=r.points;minus50|=r.points==-50;}
    if(v.score_ready&&v.threshold){
        v.impossible=pos==2&&minus50&&v.earned<=40&&40-v.lost<1&&v.score<1;
        if(v.impossible)v.goal="Neuladen empfohlen: Ziel nicht mehr erreichbar";
        else if(v.score>=v.threshold)v.goal=(v.estimated?"Ziel voraussichtlich erreicht":"Ziel aktuell erreicht")+std::string(" · ")+std::to_string(v.score-v.threshold)+" Reserve";
        else v.goal="Noch "+std::to_string(v.threshold-v.score)+" Punkte nötig";
    }
    bool conflict=false;int future=0;const int region[]={2,5,7};
    for(int i=0;i<3;++i){
        auto p=s.achievements_valid?s.markers[i]:Presence::unknown;
        auto& c=v.companions[i];
        if(p==Presence::present)c=pos>=region[i]?Companion::positive:Companion::conflict;
        else if(p==Presence::unknown)c=Companion::unknown;
        else c=pos==region[i]?Companion::active:pos<region[i]?Companion::pending:Companion::missing;
        v.positive+=c==Companion::positive;conflict|=c==Companion::conflict;
        future+=c==Companion::active||c==Companion::pending||c==Companion::unknown;
    }
    bool good=s.markers[3]==Presence::present,bad=s.markers[4]==Presence::present,full=s.markers[5]==Presence::present;
    conflict|=(good&&bad)||(full&&bad)||((good||bad)&&pos!=10)||(bad&&v.positive>=2)||(good&&v.positive<2)||(full&&v.positive!=3);
    v.forecast_valid=s.achievements_valid&&!conflict&&v.score_ready;
    if(!v.forecast_valid)v.forecast="Kapitelstatus noch nicht auswertbar";
    else if(good||full||v.positive>=2){v.forecast_good=true;v.forecast=good?"Gutes Ende erkannt":full?"Alle drei Kapitel erfolgreich":"Gutes Ende voraussichtlich gesichert";}
    else if(bad||v.positive+future<2){v.forecast_bad=true;v.forecast=bad?"Schlechtes Ende erkannt":"Gutes Ende möglicherweise gefährdet";}
    else v.forecast=v.positive==1?"Noch 1 guter Kapitel-Ausgang nötig":"Noch 2 gute Kapitel-Ausgänge nötig";
    return v;
}
}
