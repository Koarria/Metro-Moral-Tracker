#include "runtime_core.h"
#include "../ingame/src/layout.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <sstream>

namespace metrodiag {
namespace {
constexpr Address min_address=0x10000, max_address=0x0000800000000000ull;
constexpr std::uint32_t reference_root=0xFBD820;
constexpr std::size_t block_size=65536, page_size=4096, max_candidates=4096, max_layouts=16;
bool span(Address addr,std::size_t n) {
    return n && addr>=min_address && addr<max_address && n<=max_address-addr;
}
bool read_checked(const Reader& f,Address addr,void* out,std::size_t n) {
    return span(addr,n)&&f(addr,out,n);
}
template<class T> bool get(const Reader& f,Address addr,T& v) {
    return read_checked(f,addr,&v,sizeof(v));
}
std::optional<Address> add(Address p,std::int64_t d) {
    if(p>=max_address)return {};
    if(d<0) {
        const auto magnitude=static_cast<Address>(-(d+1))+1;
        if(magnitude>p)return {};
        p-=magnitude;
    } else {
        const auto n=static_cast<Address>(d);
        if(n>=max_address-p)return {};
        p+=n;
    }
    return span(p,1)?std::optional<Address>(p):std::nullopt;
}
Address pointer(const Reader& f,Address p,std::int64_t offset=0) {
    auto loc=add(p,offset); Address v=0;
    return loc&&get(f,*loc,v)&&span(v,1)?v:0;
}
std::uint16_t u16(const std::uint8_t* b) {
    return static_cast<std::uint16_t>(b[0]|(std::uint16_t(b[1])<<8));
}
std::uint32_t u32(const std::uint8_t* b) {
    return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);
}
std::int64_t d32(const std::uint8_t* b) {
    const auto v=u32(b);return v<0x80000000u?std::int64_t(v):std::int64_t(v)-0x100000000ll;
}
std::int64_t d8(std::uint8_t b) {return b<128?std::int64_t(b):std::int64_t(b)-256;}
std::string hex(std::uint32_t n) {std::ostringstream s;s<<"0x"<<std::uppercase<<std::hex<<n;return s.str();}
const char* yes(bool b){return b?"YES":"NO";}
bool writable(const Result& d,std::uint32_t target) {
    for(const auto& s:d.sections)
        if(s.writable&&!s.executable&&target>=s.rva&&std::uint64_t(target)+8<=std::uint64_t(s.rva)+s.size)return true;
    return false;
}
bool verify_module(const Result& d,Address base,std::uint32_t size,const Reader& f) {
    if(!d.valid||size!=d.image_size||!span(base,size))return false;
    std::array<std::uint8_t,64> mz{};
    if(!read_checked(f,base,mz.data(),mz.size())||mz[0]!='M'||mz[1]!='Z')return false;
    auto pe=u32(mz.data()+0x3c);
    std::array<std::uint8_t,88> h{};
    if(std::uint64_t(pe)+h.size()>size || !read_checked(f,base+pe,h.data(),h.size()))return false;
    if(u32(h.data())!=0x4550||u16(h.data()+4)!=d.machine||u32(h.data()+8)!=d.timestamp||
       u16(h.data()+24)!=0x20b||u32(h.data()+80)!=size)return false;
    const auto num=u16(h.data()+6),opt=u16(h.data()+20);
    const auto table=std::uint64_t(pe)+24+opt;
    if(opt<112||num!=d.sections.size()||table+std::uint64_t(num)*40>size)return false;
    for(std::size_t i=0;i<num;++i){
        std::array<std::uint8_t,40> sh{};
        if(!read_checked(f,base+table+i*40,sh.data(),sh.size()))return false;
        const auto vs=u32(sh.data()+8),raw=u32(sh.data()+16),flags=u32(sh.data()+36);
        const auto& s=d.sections[i];
        if(u32(sh.data()+12)!=s.rva||(vs?vs:raw)!=s.size||
           ((flags&0x20000000u)!=0)!=s.executable||((flags&0x80000000u)!=0)!=s.writable)return false;
    }
    return true;
}
struct Pattern {Bytes bytes;std::uint64_t hits=0;};
bool masked(const std::uint8_t* at,const Bytes& p) {
    return std::equal(p.begin(),p.begin()+3,at)&&std::equal(p.begin()+7,p.end(),at+7);
}
// All memory reads are bounded. The code reader never executes or invokes game instructions.
Address accessor(const Reader& f,Address pc,Address rcx,Address lo,Address hi) {
    Address rax=0;
    std::set<Address> seen;
    for(unsigned i=0;i<16;++i){
        if(pc<lo||pc>=hi||!seen.insert(pc).second)return 0;
        std::array<std::uint8_t,16> b{};
        const auto n=static_cast<std::size_t>(std::min<Address>(b.size(),hi-pc));
        if(!read_checked(f,pc,b.data(),n))return 0;
        std::optional<Address> next;
        if(b[0]==0xc3)return rax;
        if(n>=5&&b[0]==0xe9)next=add(pc,5+d32(b.data()+1));
        else if(n>=2&&b[0]==0xeb)next=add(pc,2+d8(b[1]));
        else if(n>=3&&b[0]==0x48&&((b[1]==0x8b&&b[2]==0xc1)||(b[1]==0x89&&b[2]==0xc8))){rax=rcx;next=add(pc,3);}
        else if(n>=2&&(b[0]==0x33||b[0]==0x31)&&b[1]==0xc0){rax=0;next=add(pc,2);}
        else if(n>=3&&b[0]==0x48&&(b[1]==0x8b||b[1]==0x8d)&&
           (b[2]==1||b[2]==0x41||b[2]==0x81||b[2]==0||b[2]==0x40||b[2]==0x80)){
            const auto src=(b[2]&7)==1?rcx:rax;
            if(!span(src,1))return 0;
            int len=3;std::int64_t disp=0;
            if((b[2]&0xc0)==0x40){if(n<4)return 0;len=4;disp=d8(b[3]);}
            else if((b[2]&0xc0)==0x80){if(n<7)return 0;len=7;disp=d32(b.data()+3);}
            auto loc=add(src,disp);if(!loc)return 0;
            rax=b[1]==0x8b?pointer(f,*loc):*loc;next=add(pc,len);
        } else if(n>=4&&b[0]==0x48&&(b[1]==0x83||b[1]==0x81)&&(b[2]==0xc1||b[2]==0xe9)){
            if(b[1]==0x81&&n<7)return 0;
            const auto d=b[1]==0x83?d8(b[3]):d32(b.data()+3);
            auto v=add(rcx,b[2]==0xc1?d:-d);if(!v)return 0;
            rcx=*v;next=add(pc,b[1]==0x83?4:7);
        } else if(b[0]==0x90)next=add(pc,1);
        else if(n>=4&&b[0]==0xf3&&b[1]==0x0f&&b[2]==0x1e&&b[3]==0xfa)next=add(pc,4);
        else return 0;
        if(!next)return 0;
        pc=*next;
    }
    return 0;
}
bool game_string(const Reader& f,Address p,std::string& out,std::uint16_t max) {
    auto size_addr=add(p,12), data_addr=add(p,20);std::uint16_t n=0;
    if(!size_addr||!data_addr||!get(f,*size_addr,n)||n>max)return false;
    out.resize(n);
    if(n&&!read_checked(f,*data_addr,out.data(),n))return false;
    while(!out.empty()&&out.back()==0)out.pop_back();
    return true;
}
struct Sample {
    Address root=0,level=0,manager=0,vtable=0,getter=0,player=0;
    std::string path;
    std::array<std::uint8_t,12> header{};
    Bytes entries;
    bool operator==(const Sample& b)const{
        return root==b.root&&level==b.level&&manager==b.manager&&vtable==b.vtable&&getter==b.getter&&
               player==b.player&&path==b.path&&header==b.header&&entries==b.entries;
    }
};
bool sample(const Reader& f,const Result& d,Address base,std::uint32_t root_rva,Sample& s,LayoutCheck& check) {
    if(!writable(d,root_rva))return false;
    s.root=pointer(f,base,root_rva);
    if(!s.root)return false;
    check.readable_root=true;
    s.level=pointer(f,s.root,0x130);
    if(!s.level||!game_string(f,s.level,s.path,256)||s.path.empty())return false;
    for(auto& c:s.path){if(c=='\\')c='/';if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');}
    bool known=false;for(const auto& m:maps)if(s.path==m.first){known=true;break;}
    if(!known)return false;
    check.level_recognized=true;
    s.manager=pointer(f,s.root,0x38);s.vtable=pointer(f,s.manager);s.getter=pointer(f,s.vtable,0x6e0);
    if(!s.getter||!d.text_size||std::uint64_t(d.text_rva)+d.text_size>d.image_size)return false;
    s.player=accessor(f,s.getter,s.manager,base+d.text_rva,base+d.text_rva+d.text_size);
    if(!span(s.player,1))return false;
    check.player_resolved=true;
    const auto header_addr=add(s.player,0x1818);
    if(!header_addr||!read_checked(f,*header_addr,s.header.data(),s.header.size()))return false;
    Address data=0;std::memcpy(&data,s.header.data(),8);
    const auto cap=u16(s.header.data()+8),count=u16(s.header.data()+10);
    if(count>cap||cap>4096||((cap||count)&&!span(data,1)))return false;
    check.ledger_header_valid=true;
    check.ledger_nonempty=check.ledger_nonempty||count!=0;
    s.entries.resize(std::size_t(count)*16);
    if(count&&!read_checked(f,data,s.entries.data(),s.entries.size()))return false;
    for(unsigned i=0;i<count;++i){
        const auto* entry=s.entries.data()+16*i;
        const auto points=d32(entry);Address str=0;std::memcpy(&str,entry+8,8);
        if(points>100000||points< -100000)return false;
        if(str){std::string discarded;if(!game_string(f,str,discarded,4096))return false;}
    }
    check.ledger_entries_valid=check.ledger_entries_valid||count!=0;
    // Confirm the header, entries and pointer chain did not change within this sample.
    std::array<std::uint8_t,12> header2{};Bytes entries2(s.entries.size());
    std::string path2;
    if(!read_checked(f,*header_addr,header2.data(),header2.size())||header2!=s.header||
       (count&&(!read_checked(f,data,entries2.data(),entries2.size())||entries2!=s.entries))||
       !game_string(f,s.level,path2,256))return false;
    for(auto& c:path2){if(c=='\\')c='/';if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');}
    return path2==s.path&&pointer(f,base,root_rva)==s.root&&pointer(f,s.root,0x130)==s.level&&
           pointer(f,s.root,0x38)==s.manager&&pointer(f,s.manager)==s.vtable&&pointer(f,s.vtable,0x6e0)==s.getter&&
           accessor(f,s.getter,s.manager,base+d.text_rva,base+d.text_rva+d.text_size)==s.player;
}
}
Address decode_simple_accessor(const Reader& f,Address pc,Address rcx,Address lo,Address hi){return accessor(f,pc,rcx,lo,hi);}
RuntimeResult analyze_runtime(const Result& disk,Address base,std::uint32_t module_size,const Reader& f,const Pause& pause) {
    RuntimeResult out;
    if(!verify_module(disk,base,module_size,f)){
        out.status="Could not confirm the loaded executable headers match the on-disk executable. Runtime scan not attempted.";
        return out;
    }
    out.module_verified=true;
    std::vector<Pattern> patterns;
    std::vector<std::size_t> forms;
    for(const auto& sig:signatures){
        const auto rva=static_cast<std::uint32_t>(sig.first);
        Bytes temp(sig.second.size());
        const bool in_code=std::any_of(disk.sections.begin(),disk.sections.end(),[&](const SectionRange& s){
            return s.executable&&rva>=s.rva&&std::uint64_t(rva)+temp.size()<=std::uint64_t(s.rva)+s.size;
        });
        const bool exact=in_code&&read_checked(f,base+rva,temp.data(),temp.size())&&temp==sig.second;
        out.signatures.push_back({rva,exact,0});out.exact_count+=exact?1u:0u;
        auto p=sig.second;std::fill(p.begin()+3,p.begin()+7,std::uint8_t{0});
        auto it=std::find_if(patterns.begin(),patterns.end(),[&](const Pattern& a){return a.bytes==p;});
        if(it==patterns.end()){forms.push_back(patterns.size());patterns.push_back({std::move(p),0});}
        else forms.push_back(static_cast<std::size_t>(it-patterns.begin()));
    }
    std::map<std::uint32_t,Candidate> candidates;
    LooseScan loose;
    for(const auto& s:disk.sections){
        if(!s.executable||!s.size)continue;
        out.requested_bytes+=s.size;
        if(s.size>max_file_size||std::uint64_t(s.rva)+s.size>module_size||out.requested_bytes>max_file_size){
            out.scan_limited=true;continue;
        }
        Bytes code(s.size);
        std::vector<std::pair<std::size_t,std::size_t>> ranges;
        auto run=[&](std::size_t start,std::size_t n){
            out.readable_bytes+=n;
            if(!ranges.empty()&&ranges.back().second==start)ranges.back().second+=n;
            else ranges.emplace_back(start,start+n);
        };
        for(std::size_t off=0;off<code.size();){
            const auto n=std::min(block_size,code.size()-off);
            if(read_checked(f,base+s.rva+off,code.data()+off,n))run(off,n);
            else for(std::size_t p=off;p<off+n;){
                const auto remaining=page_size-static_cast<std::size_t>((base+s.rva+p)%page_size);
                const auto q=std::min(remaining,off+n-p);
                if(read_checked(f,base+s.rva+p,code.data()+p,q))run(p,q);
                p+=q;
            }
            off+=n;
        }
        for(const auto& range:ranges){
            collect_loose_refs(disk,code.data()+range.first,range.second-range.first,s.rva+static_cast<std::uint32_t>(range.first),loose);
            if(range.second-range.first<14)continue;
            for(std::size_t pos=range.first;pos<=range.second-14;++pos){
                const auto* p=code.data()+pos;
                if(p[0]!=0x48||p[1]!=0x8b||(p[2]!=0x05&&p[2]!=0x0d))continue;
                for(std::size_t i=0;i<patterns.size();++i){
                    auto& pat=patterns[i];
                    if(pat.bytes.size()>range.second-pos||!masked(p,pat.bytes))continue;
                    ++pat.hits;
                    const auto code_rva=std::int64_t(s.rva)+static_cast<std::int64_t>(pos);
                    const auto target=code_rva+7+d32(p+3);
                    if(target<0||target>std::numeric_limits<std::uint32_t>::max()||!writable(disk,static_cast<std::uint32_t>(target)))continue;
                    const auto key=static_cast<std::uint32_t>(target);
                    auto it=candidates.find(key);
                    if(it==candidates.end()){
                        if(candidates.size()>=max_candidates){out.scan_limited=true;continue;}
                        it=candidates.emplace(key,Candidate{key,0,0,{}}).first;
                    }
                    auto& c=it->second;c.forms|=(1u<<i);++c.hits;
                    if(c.examples.size()<6)c.examples.push_back(static_cast<std::uint32_t>(code_rva));
                }
            }
        }
    }
    for(std::size_t i=0;i<forms.size();++i)out.signatures[i].masked_hits=patterns[forms[i]].hits;
    for(auto& p:candidates)out.candidates.push_back(std::move(p.second));
    std::sort(out.candidates.begin(),out.candidates.end(),[](const Candidate& a,const Candidate& b){
        if(form_count(a.forms)!=form_count(b.forms))return form_count(a.forms)>form_count(b.forms);
        if(a.hits!=b.hits)return a.hits>b.hits;
        return a.target<b.target;
    });
    // Validate only roots actually referenced by a matching code pattern. Never scan heap memory indiscriminately.
    std::vector<std::uint32_t> targets;
    if(candidates.count(reference_root))targets.push_back(reference_root);
    for(const auto& c:out.candidates){
        if(targets.size()>=max_layouts){out.scan_limited=true;break;}
        if(c.target!=reference_root)targets.push_back(c.target);
    }
    for(auto target:targets){
        LayoutCheck check;check.root_rva=target;
        // Retry transient samples (the game may still be loading). Two complete matching samples required.
        for(unsigned attempt=0;attempt<3&&!check.stable;++attempt){
            Sample a,b;
            if(!sample(f,disk,base,target,a,check))continue;
            if(pause)pause();
            if(sample(f,disk,base,target,b,check)&&a==b)check.stable=true;
        }
        out.layouts.push_back(check);
    }
    if(out.readable_bytes>0)out.deep=discover_layouts(disk,base,f,pause,loose,out.candidates);
    if(out.readable_bytes==0)out.status="No executable pages could be read. Runtime signatures cannot be evaluated.";
    else if(std::any_of(out.layouts.begin(),out.layouts.end(),[](const LayoutCheck& c){return c.stable;}))
        out.status="Stable candidate pointer chain and ledger header verified with two read-only runtime samples. Check entry-test status above; overlay rendering remains untested.";
    else if(out.candidates.empty())out.status="No matching runtime root reference. Further investigation needed.";
    else out.status="Runtime candidate(s) found, but known campaign/player/ledger layout not confirmed. Load a campaign checkpoint and retry.";
    return out;
}
std::string runtime_report(const RuntimeResult& r){
    std::ostringstream s;
    s<<"\n=== LIVE GAME PROCESS (READ ONLY) ===\n"
     <<"Loaded module headers match disk: "<<yes(r.module_verified)<<"\n";
    if(r.module_verified){
        s<<"Executable section bytes read: "<<r.readable_bytes<<"/"<<r.requested_bytes
         <<" (unreadable pages excluded)\n"
         <<"Exact live reference signatures: "<<r.exact_count<<"/"<<r.signatures.size()<<"\n";
        for(const auto& v:r.signatures)s<<"  Reference "<<hex(v.reference_rva)<<": exact="<<yes(v.exact)
           <<", masked pattern matches="<<v.masked_hits<<"\n";
        s<<"Live candidate root RVAs (relative to main module):\n";
        if(r.candidates.empty())s<<"  None.\n";
        for(std::size_t i=0;i<std::min(r.candidates.size(),max_layouts);++i){
            const auto& c=r.candidates[i];s<<"  Target "<<hex(c.target)<<": hits="<<c.hits<<", distinct shapes="<<form_count(c.forms)<<", code RVAs=";
            for(std::size_t j=0;j<c.examples.size();++j)s<<(j?", ":"")<<hex(c.examples[j]);
            s<<"\n";
        }
        s<<"Runtime layout tests (known Steam offsets; stage reached during samples; no save contents reported):\n";
        if(r.layouts.empty())s<<"  No candidate available to test.\n";
        for(const auto& c:r.layouts)s<<"  Root "<<hex(c.root_rva)<<": pointer="<<yes(c.readable_root)<<", campaign="<<yes(c.level_recognized)
         <<", player="<<yes(c.player_resolved)<<", ledger header="<<yes(c.ledger_header_valid)<<", ledger entries="<<(c.ledger_header_valid&&!c.ledger_nonempty?"EMPTY / NOT TESTED":yes(c.ledger_entries_valid))
         <<", stable two samples="<<yes(c.stable)<<"\n";
        if(r.scan_limited)s<<"Scan/candidate bounds reached; additional evidence may be omitted.\n";
    }
    s<<"Reference-layout assessment: "<<r.status<<"\n"
     <<deep_report(r.deep)
     <<"No graphics hooks were installed or tested. No process memory was modified.\n"
     <<"No absolute memory addresses, executable bytes, campaign names, scores, records, account data or installation paths are included.\n"
     <<"Copy and paste this text report for the mod developer.\n";
    return s.str();
}
}
