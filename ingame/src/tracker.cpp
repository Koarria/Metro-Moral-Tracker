#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "game_identity.h"
#include <array>
#include <algorithm>
#include <cstring>
#include <mutex>
#include <optional>
#include <set>
#include <vector>
#include <string>
#include "layout.h"
#include "tracker.h"
#include "diagnostic.h"
static std::mutex mx;
static TrackerView view;
TrackerView tracker_view(){ std::lock_guard<std::mutex> l(mx); return view; }
static void publish(const TrackerView& v){ std::lock_guard<std::mutex> l(mx); view=v; }
static bool ptr(uintptr_t p){return p>=0x10000 && p<0x0000800000000000ULL;}
static bool read(uintptr_t p,void* out,size_t n){ SIZE_T got=0; return ptr(p)&&n&&ptr(p+n-1)&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(p),out,n,&got)&&got==n; }
template<class T> static bool get(uintptr_t p,T& v){return read(p,&v,sizeof(v));}
static uintptr_t pointer(uintptr_t p){uintptr_t v=0; return get(p,v)?v:0;}
static uintptr_t accessor(uintptr_t pc,uintptr_t rcx,uintptr_t lo,uintptr_t hi){
 uintptr_t rax=0;std::set<uintptr_t> seen;
 for(int i=0;i<16;++i){if(pc<lo||pc>=hi||!seen.insert(pc).second)return 0; unsigned char b[16]{};size_t n=std::min<size_t>(16,hi-pc);if(!read(pc,b,n))return 0;
 auto d8=[&](int k){return static_cast<int64_t>(static_cast<int8_t>(b[k]));};auto d32=[&](int k){int32_t d;memcpy(&d,b+k,4);return static_cast<int64_t>(d);};
 if(b[0]==0xc3)return rax;
 if(b[0]==0xe9&&n>=5){pc+=5+d32(1);continue;}if(b[0]==0xeb&&n>=2){pc+=2+d8(1);continue;}
 if(n>=3&&b[0]==0x48&&((b[1]==0x8b&&b[2]==0xc1)||(b[1]==0x89&&b[2]==0xc8))){rax=rcx;pc+=3;}
 else if(n>=2&&(b[0]==0x33||b[0]==0x31)&&b[1]==0xc0){rax=0;pc+=2;}
 else if(n>=3&&b[0]==0x48&&(b[1]==0x8b||b[1]==0x8d)&&(b[2]==1||b[2]==0x41||b[2]==0x81||b[2]==0||b[2]==0x40||b[2]==0x80)){
 uintptr_t src=(b[2]&7)==1?rcx:rax;if(!ptr(src))return 0;int len=3;int64_t disp=0;if((b[2]&0xc0)==0x40){if(n<4)return 0;len=4;disp=d8(3);}else if((b[2]&0xc0)==0x80){if(n<7)return 0;len=7;disp=d32(3);}auto loc=src+disp;if(!ptr(loc))return 0;rax=b[1]==0x8b?pointer(loc):loc;pc+=len;}
 else if(n>=4&&b[0]==0x48&&(b[1]==0x83||b[1]==0x81)&&(b[2]==0xc1||b[2]==0xe9)){if(b[1]==0x81&&n<7)return 0;auto d=b[1]==0x83?d8(3):d32(3);rcx+=b[2]==0xc1?d:-d;pc+=b[1]==0x83?4:7;}
 else if(b[0]==0x90)++pc;else if(n>=4&&memcmp(b,"\xf3\x0f\x1e\xfa",4)==0)pc+=4;else return 0;
 }return 0;
}

struct Sample{std::vector<Record> records;std::string path,chapter;uintptr_t root=0,level=0,player=0;bool operator==(const Sample& b)const{return records==b.records&&path==b.path&&root==b.root&&level==b.level&&player==b.player;}};
static bool str(uintptr_t p,std::string& s,unsigned max){uint16_t n=0;if(!ptr(p)||!get(p+12,n)||n>max)return false;s.resize(n);if(n&&!read(p+20,s.data(),n))return false;while(!s.empty()&&s.back()==0)s.pop_back();return true;}
static bool sample(uintptr_t base,Sample& s){
 DIAG_FIRST("Tracker sample: root read begin");
 s.root=pointer(base+0xFBD820);if(!ptr(s.root))return false;DIAG_FIRST("Tracker sample: root pointer accepted");s.level=pointer(s.root+0x130);if(!str(s.level,s.path,256)||s.path.empty())return false;
 for(char& c:s.path){if(c=='\\')c='/';if(c>='A'&&c<='Z')c+=32;}
 for(auto& m:maps)if(s.path==m.first)s.chapter=m.second;if(s.chapter.empty())return false;DIAG_FIRST("Tracker sample: recognized campaign layout");
 auto mgr=pointer(s.root+0x38),vt=pointer(mgr),getter=pointer(vt+0x6e0);s.player=accessor(getter,mgr,base+textRva,base+textRva+textSize);if(!ptr(s.player))return false;DIAG_FIRST("Tracker sample: player accessor accepted");
 std::array<unsigned char,12> h{},h2{};if(!read(s.player+0x1818,h.data(),h.size()))return false;uintptr_t data;uint16_t cap,count;memcpy(&data,h.data(),8);memcpy(&cap,h.data()+8,2);memcpy(&count,h.data()+10,2);if(count>cap||cap>4096||((cap||count)&&!ptr(data)))return false;
 DIAG_FIRST("Tracker sample: ledger header accepted");
 std::vector<unsigned char> raw(count*16),again(raw.size());if(count&&!read(data,raw.data(),raw.size()))return false;
 for(unsigned i=0;i<count;++i){int32_t points;uintptr_t p;memcpy(&points,raw.data()+16*i,4);memcpy(&p,raw.data()+16*i+8,8);std::string comment;if(points>100000||points< -100000||(p&&!str(p,comment,4096)))return false;s.records.emplace_back(points,std::move(comment));}
 DIAG_FIRST("Tracker sample: ledger entry reading returned");
 if(!read(s.player+0x1818,h2.data(),h2.size())||h!=h2||(count&&(!read(data,again.data(),again.size())||raw!=again)))return false;
 std::string path;if(!str(s.level,path,256))return false;for(char& c:path){if(c=='\\')c='/';if(c>='A'&&c<='Z')c+=32;}
 return path==s.path&&pointer(base+0xFBD820)==s.root&&pointer(s.root+0x130)==s.level&&pointer(s.root+0x38)==mgr&&pointer(mgr)==vt&&pointer(vt+0x6e0)==getter&&accessor(getter,mgr,base+textRva,base+textRva+textSize)==s.player;
}
void tracker_run(){try{
 TrackerView v;auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));bool gate=false;std::optional<Sample> pending,last;
 for(;;){if(!gate)gate=game_identity::live_reference_available();
 if(gate){DIAG_FIRST("Tracker worker: live reference ready");}
 Sample s;if(!gate||!sample(base,s)){DIAG_FIRST("Tracker worker: waiting for valid campaign data (normal in menus)");pending.reset();last.reset();v=TrackerView{};v.status=gate?"Waiting for stable campaign data":"Waiting for level code";publish(v);}
 else if(!pending||!(*pending==s)){DIAG_FIRST("Tracker worker: first complete sample accepted; awaiting stability");pending=s;if(!last||last->path!=s.path||last->player!=s.player||last->root!=s.root||last->level!=s.level){last.reset();v=TrackerView{};v.status="Confirming campaign data";publish(v);}}
 else {if(!last||!(*last==s)){TrackerView next;next.valid=true;next.records=s.records;next.status="Live";next.chapter=s.chapter;next.count=static_cast<int>(s.records.size());for(auto& r:s.records){next.total+=r.first;if(r.first>0)next.positive+=r.first;else next.negative-=r.first;}
 if(last){auto delta=diff(last->records,s.records);if(!delta.removed.empty())next.change="Save / event list changed";else if(!delta.added.empty()){int sum=0;for(auto& r:delta.added)sum+=r.first;next.change="New events: "+std::to_string(delta.added.size())+" | net "+std::to_string(sum);}}v=next;last=s;publish(v);DIAG_FIRST("Tracker worker: stable data published (no values logged)");}}
 Sleep(500);}
 }catch(...){DIAG("Tracker worker: C++ exception caught");TrackerView v;v.status="Tracker worker stopped (exception)";publish(v);}}
