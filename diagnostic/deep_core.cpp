#include "deep_core.h"
#include "../ingame/src/layout.h"
#include "known_event_ids.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <limits>
#include <optional>
#include <set>
#include <sstream>
#include <tuple>

namespace metrodiag {
namespace {
constexpr Address lower=0x10000,upper=0x0000800000000000ull;
constexpr std::uint32_t ref_root=0xFBD820,ref_level=0x130,ref_manager=0x38,ref_getter=0x6E0,ref_ledger=0x1818;
constexpr std::size_t max_global_roots=32768, max_roots=1024, full_root_limit=48, max_campaigns=12, max_players=192, max_getters=48, max_layouts=12;
constexpr std::size_t max_reads=100000, max_read_bytes=64*1024*1024;
bool span(Address p,std::size_t n){return n&&p>=lower&&p<upper&&n<=upper-p;}
bool ptr(Address p){return span(p,1);}
std::uint16_t u16(const std::uint8_t* p){return static_cast<std::uint16_t>(p[0]|(std::uint16_t(p[1])<<8));}
std::uint32_t u32(const std::uint8_t* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
std::uint64_t u64(const std::uint8_t* p){return std::uint64_t(u32(p))|(std::uint64_t(u32(p+4))<<32);}
std::int64_t signed32(const std::uint8_t* p){auto v=u32(p);return v<0x80000000u?std::int64_t(v):std::int64_t(v)-0x100000000ll;}
std::string hex(std::uint32_t v){std::ostringstream s;s<<"0x"<<std::hex<<std::uppercase<<v;return s.str();}
bool data_rva(const Result& d,std::uint32_t rva,bool writable){
    for(const auto& s:d.sections)if(!s.executable&&(!writable||s.writable)&&rva>=s.rva&&
        std::uint64_t(rva)+8<=std::uint64_t(s.rva)+s.size)return true;
    return false;
}
bool text_addr(const Result& d,Address base,Address p){
    return p>=base+d.text_rva&&p<base+d.text_rva+d.text_size;
}
bool module_data(const Result& d,Address base,Address p){
    return p>=base&&p-base<=std::numeric_limits<std::uint32_t>::max()&&data_rva(d,static_cast<std::uint32_t>(p-base),false);
}
struct Budget {
    const Reader& source;
    unsigned calls=0;
    std::size_t bytes=0;
    bool limited=false, variants_limited=false;
    const std::chrono::steady_clock::time_point deadline=std::chrono::steady_clock::now()+std::chrono::seconds(40);
    bool read(Address p,void* out,std::size_t n){
        if(!span(p,n))return false;
        if(limited||calls>=max_reads||n>max_read_bytes-bytes||((calls&255u)==0&&std::chrono::steady_clock::now()>deadline)){limited=true;return false;}
        ++calls;bytes+=n;return source(p,out,n);
    }
    Address pointer(Address p){std::array<std::uint8_t,8> b{};return read(p,b.data(),b.size())&&ptr(u64(b.data()))?u64(b.data()):0;}
};
// Decode only a simple 64-bit load from the register used by the RIP-relative MOV.
// Looking at nearby byte positions is heuristic; only a validated data layout is strong evidence.
std::optional<std::uint32_t> member_load(const std::uint8_t* p,std::size_t n,unsigned source){
    if(n<4||(p[0]&0xf8)!=0x48||p[1]!=0x8b)return {};
    const auto mod=p[2]>>6, rm=p[2]&7;
    if(mod!=1&&mod!=2)return {};
    unsigned reg=static_cast<unsigned>(rm)+((p[0]&1)?8u:0u);
    std::size_t disp=3;
    if(rm==4){
        if(n<5||(p[3]&0x38)!=0x20||(p[0]&2))return {}; // SIB without index only
        reg=static_cast<unsigned>(p[3]&7)+((p[0]&1)?8u:0u);
        disp=4;
    }
    if(reg!=source)return {};
    std::int64_t offset=0;
    if(mod==1){if(n<disp+1)return {};offset=p[disp]<128?p[disp]:std::int64_t(p[disp])-256;}
    else {if(n<disp+4)return {};offset=signed32(p+disp);}
    if(offset<0||offset>0x800||offset%8)return {};
    return static_cast<std::uint32_t>(offset);
}
void add_unique(std::vector<std::uint32_t>& v,std::uint32_t x){if(std::find(v.begin(),v.end(),x)==v.end())v.push_back(x);}
std::vector<std::uint32_t> around(std::uint32_t center,std::uint32_t lo,std::uint32_t hi,std::uint32_t step){
    std::vector<std::uint32_t> out;
    if(center>=lo&&center<=hi)add_unique(out,center);
    for(std::uint32_t delta=step;delta<=hi-lo+step;delta+=step){
        if(delta<=center&&center-delta>=lo&&center-delta<=hi)add_unique(out,center-delta);
        if(center+delta>=lo&&center+delta<=hi)add_unique(out,center+delta);
    }
    return out;
}
const std::vector<StringLayout>& strings(){
    static const auto list=[]{
        std::vector<StringLayout> v{{12,20}};
        for(std::uint32_t l=0;l<=32;l+=4)for(std::uint32_t d=l+4;d<=l+16;d+=4){
            StringLayout s{l,d};if(std::find(v.begin(),v.end(),s)==v.end())v.push_back(s);
        }
        return v;
    }();
    return list;
}
void normalize(std::string& str){for(auto& c:str){if(c=='\\')c='/';if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');}}
bool known_level(const std::string& str){return std::any_of(std::begin(maps),std::end(maps),[&](const auto& m){return str==m.first;});}
bool event_id(const std::string& s){
    if(s.size()<8||s.size()>128||s.compare(0,6,"karma_")!=0)return false;
    return std::all_of(s.begin(),s.end(),[](char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_';});
}
bool decode_string(const std::uint8_t* b,std::size_t n,const StringLayout& l,std::size_t max,std::string& out){
    if(l.length+2>n||l.data>n)return false;
    const auto len=u16(b+l.length);if(!len||len>max||len>n-l.data)return false;
    out.assign(reinterpret_cast<const char*>(b+l.data),len);
    while(!out.empty()&&out.back()==0)out.pop_back();
    return !out.empty()&&out.find('\0')==std::string::npos;
}
bool read_string(Budget& budget,Address p,const StringLayout& l,std::string& out,std::size_t max=4096,bool allow_empty=false){
    std::array<std::uint8_t,2> n{};
    if(!budget.read(p+l.length,n.data(),2))return false;
    const auto len=u16(n.data());
    if(len>max)return false;
    if(!len){out.clear();return allow_empty;}
    out.resize(len);
    if(!budget.read(p+l.data,out.data(),len))return false;
    while(!out.empty()&&out.back()==0)out.pop_back();
    return (allow_empty||!out.empty())&&out.find('\0')==std::string::npos;
}
std::optional<StringLayout> level_string(Budget& budget,Address p,std::string& result){
    // A small bounded object read, never a heap or memory dump.
    std::array<std::uint8_t,128> b{};
    for(auto n:{b.size(),std::size_t(80),std::size_t(48)}){
        if(!budget.read(p,b.data(),n))continue;
        for(const auto& l:strings()){
            std::string candidate;
            if(decode_string(b.data(),n,l,64,candidate)){
                normalize(candidate);
                if(known_level(candidate)){result=std::move(candidate);return l;}
            }
        }
        return {};
    }
    return {};
}
struct EntryShape {std::uint32_t stride,points,comment;};
const std::vector<EntryShape>& entry_shapes(){
    static const auto shapes=[]{
        std::vector<EntryShape> v{{16,0,8}};
        for(auto stride:{16u,24u,32u})for(std::uint32_t points=0;points+4<=stride;points+=4)
            for(std::uint32_t comment=0;comment+8<=stride;comment+=8){
                if((points<comment+8&&comment<points+4)||(stride==16&&points==0&&comment==8))continue;
                v.push_back({stride,points,comment});
            }
        return v;
    }();return shapes;
}
struct Header {Address data=0;std::uint32_t cap=0,count=0;};
bool header(const std::uint8_t* b,const LedgerLayout& l,Header& h){
    h.data=u64(b);
    h.cap=l.width==2?u16(b+l.cap_offset):u32(b+l.cap_offset);
    h.count=l.width==2?u16(b+l.count_offset):u32(b+l.count_offset);
    // Empty vectors are ubiquitous and cannot identify an alternative moral ledger.
    return ptr(h.data)&&h.count>0&&h.count<=h.cap&&h.cap<=4096;
}
bool get_header(Budget& b,Address player,const LedgerLayout& l,Header& h){
    std::array<std::uint8_t,16> x{};
    return b.read(player+l.data_offset,x.data(),x.size())&&header(x.data(),l,h);
}
struct Snapshot {
    Address root=0,level=0,manager=0,vtable=0,getter=0,player=0;
    Header h;
    std::string path;
    Bytes records;
    std::vector<std::string> ids;
    bool catalog_evidence=false;
    bool equals(const Snapshot& b)const{
        return root==b.root&&level==b.level&&manager==b.manager&&vtable==b.vtable&&getter==b.getter&&player==b.player&&
            h.data==b.h.data&&h.cap==b.h.cap&&h.count==b.h.count&&path==b.path&&records==b.records&&ids==b.ids;
    }
};
bool entry_evidence(Budget& b,const std::uint8_t* row,const LedgerLayout& l,bool& evidence,std::string* out){
    const auto points=signed32(row+l.points_offset);if(points>100000||points< -100000)return false;
    const auto comment=u64(row+l.comment_offset);
    if(!comment){if(out)out->clear();return true;}
    if(!ptr(comment))return false;
    std::string id;if(!read_string(b,comment,l.comment_string,id,4096,true))return false;
    evidence=evidence||(points!=0&&event_id(id));
    if(out)*out=std::move(id);
    return true;
}
bool validate_entries(Budget& b,Address player,const LedgerLayout& l,Snapshot& s){
    if(!get_header(b,player,l,s.h))return false;
    s.records.resize(std::size_t(s.h.count)*l.stride);
    if(!b.read(s.h.data,s.records.data(),s.records.size()))return false;
    bool evidence=false;s.ids.resize(s.h.count);
    for(std::size_t i=0;i<s.h.count;++i)
        if(!entry_evidence(b,s.records.data()+i*l.stride,l,evidence,&s.ids[i]))return false;
    s.catalog_evidence=std::any_of(s.ids.begin(),s.ids.end(),[](const auto& id){return std::binary_search(std::begin(known_event_ids),std::end(known_event_ids),std::string_view(id));});
    Header again;Bytes copy(s.records.size());
    return evidence&&get_header(b,player,l,again)&&again.data==s.h.data&&again.cap==s.h.cap&&again.count==s.h.count&&
        b.read(s.h.data,copy.data(),copy.size())&&copy==s.records;
}
std::vector<LedgerLayout> find_ledgers(Budget& b,Address player,const StringLayout& chapter_string,bool full){
    std::vector<LedgerLayout> found;
    auto offsets=full?around(ref_ledger,0,0x4000,8):std::vector<std::uint32_t>{ref_ledger};
    std::vector<std::pair<std::uint32_t,std::array<std::uint8_t,16>>> headers;
    // Read bounded ranges of the candidate player object once; fall back to individual header reads
    // for the original offset and nearby offsets if some object pages cannot be read.
    std::vector<std::uint8_t> bytes(0x4010);
    std::array<bool,5> pages{};
    if(full){
        for(std::size_t i=0;i<pages.size();++i){
            const auto o=i*4096;const auto n=std::min<std::size_t>(4096,bytes.size()-o);
            pages[i]=b.read(player+o,bytes.data()+o,n);
        }
    }
    for(auto off:offsets){
        if(b.limited)break;
        std::array<std::uint8_t,16> h{};
        if(full&&pages[off/4096]&&pages[(off+15)/4096])std::copy_n(bytes.data()+off,h.size(),h.data());
        else if((!full||off==ref_ledger||off%4096>=4080)&&!b.read(player+off,h.data(),h.size()))continue;
        else if(full&&off!=ref_ledger&&off%4096<4080)continue;
        if(ptr(u64(h.data())))headers.emplace_back(off,h);
    }
    for(const auto& [off,raw]:headers){
        if(b.limited||found.size()>=4)break;
        for(const auto& form:std::array<std::array<std::uint32_t,3>,4>{{{{8,10,2}},{{10,8,2}},{{8,12,4}},{{12,8,4}}}}){
            LedgerLayout l;l.data_offset=off;l.cap_offset=form[0];l.count_offset=form[1];l.width=form[2];
            Header h;if(!header(raw.data(),l,h))continue;
            // Do not guess from generic vector headers: at least one real moral-event-style
            // identifier and a plausible nonzero point value must be present in the records.
            std::vector<StringLayout> enc{{12,20}};
            if(!(chapter_string==enc[0]))enc.push_back(chapter_string);
            for(const auto& e:entry_shapes()){
                if(b.limited)break;
                l.stride=e.stride;l.points_offset=e.points;l.comment_offset=e.comment;
                const auto preview_count=std::min<std::uint32_t>(h.count,8);
                Bytes preview(std::size_t(preview_count)*l.stride);
                if(!b.read(h.data,preview.data(),preview.size()))continue;
                auto possible=enc;
                for(std::uint32_t i=0;i<preview_count;++i){
                    const auto* row=preview.data()+i*l.stride;const auto comment=u64(row+l.comment_offset);
                    if(!ptr(comment)||signed32(row+l.points_offset)==0)continue;
                    std::array<std::uint8_t,192> obj{};
                    if(!b.read(comment,obj.data(),obj.size()))continue;
                    for(const auto& st:strings()){
                        std::string id;
                        if(decode_string(obj.data(),obj.size(),st,128,id)&&event_id(id)&&std::find(possible.begin(),possible.end(),st)==possible.end())possible.push_back(st);
                    }
                    if(possible.size()>enc.size())break;
                }
                for(const auto& st:possible){
                    l.comment_string=st;bool plausible=true,evidence=false;
                    for(std::uint32_t i=0;i<preview_count;++i)
                        if(!entry_evidence(b,preview.data()+i*l.stride,l,evidence,nullptr)){plausible=false;break;}
                    if(!plausible||!evidence)continue;
                    Snapshot s;if(validate_entries(b,player,l,s)){found.push_back(l);break;}
                }
                if(found.size()>=4)break;
            }
            if(found.size()>=4)break;
        }
    }
    if(found.size()>=4)b.variants_limited=true;
    return found;
}
bool take_sample(Budget& b,const Reader& f,const Result& d,Address base,const DeepLayout& l,Snapshot& s){
    s.root=b.pointer(base+l.root.rva);if(!s.root)return false;
    s.level=b.pointer(s.root+l.root.level_offset);if(!s.level||!read_string(b,s.level,l.root.level_string,s.path,64))return false;
    normalize(s.path);if(!known_level(s.path))return false;
    s.manager=b.pointer(s.root+l.manager_offset);if(!s.manager)return false;
    if(l.direct_player)s.player=b.pointer(s.manager+l.direct_player_offset);
    else{
        s.vtable=b.pointer(s.manager);if(!s.vtable)return false;
        s.getter=b.pointer(s.vtable+l.vtable_slot);
        if(!text_addr(d,base,s.getter)||s.getter-base!=l.getter_rva)return false;
        s.player=decode_simple_accessor(f,s.getter,s.manager,base+d.text_rva,base+d.text_rva+d.text_size);
    }
    if(!ptr(s.player)||!validate_entries(b,s.player,l.ledger,s))return false;
    return b.pointer(base+l.root.rva)==s.root&&b.pointer(s.root+l.root.level_offset)==s.level&&
        b.pointer(s.root+l.manager_offset)==s.manager&&
        (l.direct_player?b.pointer(s.manager+l.direct_player_offset)==s.player:
            b.pointer(s.manager)==s.vtable&&b.pointer(s.vtable+l.vtable_slot)==s.getter&&
            decode_simple_accessor(f,s.getter,s.manager,base+d.text_rva,base+d.text_rva+d.text_size)==s.player);
}
bool reference_layout(const DeepLayout& l){
    const auto& v=l.ledger;
    return l.root.rva==ref_root&&l.root.level_offset==ref_level&&l.root.level_string==StringLayout{12,20}
        &&l.manager_offset==ref_manager&&!l.direct_player&&l.vtable_slot==ref_getter&&
        v.data_offset==ref_ledger&&v.cap_offset==8&&v.count_offset==10&&v.width==2&&
        v.stride==16&&v.points_offset==0&&v.comment_offset==8&&v.comment_string==StringLayout{12,20};
}
bool equal_layout(const DeepLayout& a,const DeepLayout& b){
    const auto& x=a.ledger;const auto& y=b.ledger;
    return a.root.rva==b.root.rva&&a.root.level_offset==b.root.level_offset&&a.root.level_string==b.root.level_string&&
        a.manager_offset==b.manager_offset&&a.vtable_slot==b.vtable_slot&&a.getter_rva==b.getter_rva&&
        a.direct_player==b.direct_player&&a.direct_player_offset==b.direct_player_offset&&
        x.data_offset==y.data_offset&&x.cap_offset==y.cap_offset&&x.count_offset==y.count_offset&&x.width==y.width&&
        x.stride==y.stride&&x.points_offset==y.points_offset&&x.comment_offset==y.comment_offset&&x.comment_string==y.comment_string;
}
}
void collect_loose_refs(const Result& d,const std::uint8_t* data,std::size_t size,std::uint32_t start,LooseScan& scan){
    if(size<7)return;
    for(std::size_t pos=0;pos<=size-7;++pos){
        const auto* p=data+pos;
        if((p[0]&0xf8)!=0x48||p[1]!=0x8b||(p[2]&0xc7)!=5)continue;
        const auto rva=std::int64_t(start)+static_cast<std::int64_t>(pos),target=rva+7+signed32(p+3);
        if(target<0||target>std::numeric_limits<std::uint32_t>::max()||!data_rva(d,static_cast<std::uint32_t>(target),true))continue;
        const unsigned reg=static_cast<unsigned>((p[2]>>3)&7)+((p[0]&4)?8u:0u);
        // Prefer evidence of a subsequent dereference of the same register.
        // This is not a full disassembler and instruction-boundary ambiguity is expected.
        std::set<std::uint32_t> members;
        for(std::size_t j=7;j<std::min<std::size_t>(size-pos,27);++j){
            auto m=member_load(p+j,size-pos-j,reg);if(m)members.insert(*m);
        }
        if(members.empty())continue;
        const auto key=static_cast<std::uint32_t>(target);
        auto it=scan.roots.find(key);
        if(it==scan.roots.end()){
            if(scan.roots.size()>=max_global_roots){scan.limited=true;continue;}
            it=scan.roots.emplace(key,LooseRoot{key,static_cast<std::uint32_t>(rva),0,{}}).first;
        }
        auto& root=it->second;++root.references;
        for(auto m:members){
            if(root.members.size()>=32&&!root.members.count(m)){scan.limited=true;continue;}
            ++root.members[m];
        }
    }
}
DeepResult discover_layouts(const Result& d,Address base,const Reader& source,const Pause& pause,const LooseScan& loose,const std::vector<Candidate>& exact){
    DeepResult out;out.performed=true;out.loose_roots=static_cast<unsigned>(loose.roots.size());out.limited=loose.limited;
    Budget b{source};const Reader f=[&](Address p,void* data,std::size_t n){return b.read(p,data,n);};
    std::vector<std::uint32_t> roots;
    if(data_rva(d,ref_root,true))add_unique(roots,ref_root);
    for(const auto& c:exact){if(roots.size()>=max_roots){out.limited=true;break;}add_unique(roots,c.target);}
    const auto priority=roots.size();
    std::vector<const LooseRoot*> scores;
    for(const auto& [r,c]:loose.roots){(void)r;scores.push_back(&c);}
    auto rank=[](const LooseRoot& a){
        unsigned near=0,exact_offset=0;
        for(const auto& [off,hits]:a.members){if(off==ref_level)exact_offset=hits;if(off>=0x100&&off<=0x180)near+=hits;}
        return std::make_tuple(exact_offset>0,near,a.references);
    };
    std::sort(scores.begin(),scores.end(),[&](const LooseRoot* a,const LooseRoot* c){if(rank(*a)!=rank(*c))return rank(*a)>rank(*c);return a->rva<c->rva;});
    for(auto* c:scores){if(roots.size()>=max_roots){out.limited=true;break;}add_unique(roots,c->rva);}
    for(std::size_t ri=0;ri<roots.size()&&!b.limited;++ri){
        if(out.campaigns.size()>=max_campaigns){out.limited=true;break;}
        const auto rva=roots[ri];++out.roots_examined;
        if(!data_rva(d,rva,true))continue;
        const auto root=b.pointer(base+rva);if(!root)continue;
        std::vector<std::uint32_t> offsets{ref_level};
        auto lr=loose.roots.find(rva);
        if(lr!=loose.roots.end()){
            std::vector<std::pair<std::uint32_t,unsigned>> ranked(lr->second.members.begin(),lr->second.members.end());
            std::sort(ranked.begin(),ranked.end(),[](const auto& a,const auto& c){if(a.second!=c.second)return a.second>c.second;return a.first<c.first;});
            for(const auto& m:ranked)add_unique(offsets,m.first);
        }
        if(ri<priority||ri<full_root_limit)for(auto off:around(ref_level,0,0x800,8))add_unique(offsets,off);
        for(auto off:offsets){
            if(b.limited||out.campaigns.size()>=max_campaigns)break;
            const auto level=b.pointer(root+off);if(!level)continue;
            std::string path;const auto enc=level_string(b,level,path);if(!enc)continue;
            const DeepRoot candidate{rva,off,lr==loose.roots.end()?0:lr->second.first_code_rva,lr==loose.roots.end()?0u:lr->second.references,*enc};
            // Re-read the root and chapter pointer before pursuing object members.
            if(b.pointer(base+rva)==root&&b.pointer(root+off)==level)out.campaigns.push_back(candidate);
            // Do not follow multiple aliases of the same root in a single scan; the first is best-ranked.
            break;
        }
    }
    // Probe only roots that actually contained a known campaign identifier.
    for(const auto& campaign:out.campaigns){
        if(b.limited||out.layouts.size()>=max_layouts)break;
        const auto root=b.pointer(base+campaign.rva);if(!root)continue;
        // First pass: known and nearby getter nodes. Second: alternate vtable slots
        // and direct manager members, with strong nonempty ledger evidence.
        std::set<Address> checked_players;
        std::vector<std::uint32_t> managers{ref_manager};
        std::vector<std::tuple<Address,DeepLayout>> getters;
        for(auto mo:around(ref_manager,0,0x400,8)){
            if(b.limited||getters.size()>=max_getters)break;
            if(mo==campaign.level_offset)continue;
            const auto manager=b.pointer(root+mo);if(!manager)continue;
            const auto vt=b.pointer(manager);if(!vt)continue;
            if(mo!=ref_manager&&!module_data(d,base,vt))continue;
            add_unique(managers,mo);
            const auto slots=module_data(d,base,vt)?around(ref_getter,0,0xC00,8):around(ref_getter,0x500,0x900,8);
            for(auto slot:slots){
                if(b.limited||getters.size()>=max_getters)break;
                if(module_data(d,base,vt)&&!module_data(d,base,vt+slot))continue;
                const auto getter=b.pointer(vt+slot);
                if(!text_addr(d,base,getter))continue;
                const auto player=decode_simple_accessor(f,getter,manager,base+d.text_rva,base+d.text_rva+d.text_size);
                if(!ptr(player)||!checked_players.insert(player).second)continue;
                DeepLayout l;l.root=campaign;l.manager_offset=mo;l.vtable_slot=slot;l.getter_rva=static_cast<std::uint32_t>(getter-base);
                getters.emplace_back(player,l);
            }
        }
        auto examine=[&](Address player,DeepLayout l,bool full){
            if(b.limited||out.layouts.size()>=max_layouts||out.players_examined>=max_players){out.limited=true;return;}
            ++out.players_examined;
            for(const auto& ledger:find_ledgers(b,player,campaign.level_string,full)){
                if(b.limited||out.layouts.size()>=max_layouts)break;
                l.ledger=ledger;l.event_evidence=true;
                if(std::any_of(out.layouts.begin(),out.layouts.end(),[&](const DeepLayout& a){return equal_layout(a,l);}))continue;
                Snapshot a,c,e;
                if(take_sample(b,f,d,base,l,a)){
                    l.catalog_evidence=a.catalog_evidence;
                    if(pause)pause();
                    if(take_sample(b,f,d,base,l,c)&&a.equals(c)){
                        if(pause)pause();
                        if(take_sample(b,f,d,base,l,e)&&a.equals(e))l.stable=true;
                    }
                }
                out.layouts.push_back(l);
            }
        };
        // Exact offset quick check for every decoded getter before the wider object search.
        for(auto& [player,l]:getters){if(out.players_examined>=max_players||b.limited)break;examine(player,l,false);}
        bool stable=std::any_of(out.layouts.begin(),out.layouts.end(),[&](const DeepLayout& l){return l.root.rva==campaign.rva&&l.stable;});
        if(!stable){
            for(auto& [player,l]:getters){
                if(out.players_examined>=max_players||b.limited)break;
                examine(player,l,true);
                if(std::any_of(out.layouts.begin(),out.layouts.end(),[&](const DeepLayout& x){return x.root.rva==campaign.rva&&x.stable;}))break;
            }
        }
        stable=std::any_of(out.layouts.begin(),out.layouts.end(),[&](const DeepLayout& l){return l.root.rva==campaign.rva&&l.stable;});
        if(!stable&&!b.limited){
            // A changed accessor may not be decodable. Only follow direct child pointers
            // from the known manager offset or a code/vtable-backed manager candidate.
            for(const auto& [p,l]:getters){(void)p;add_unique(managers,l.manager_offset);}
            for(auto mo:managers){
                if(b.limited||out.players_examined>=max_players)break;
                const auto manager=b.pointer(root+mo);if(!manager)continue;
                for(auto off:around(0x18,0,0x400,8)){
                    if(b.limited||out.players_examined>=max_players)break;
                    const auto player=b.pointer(manager+off);
                    if(!ptr(player)||!checked_players.insert(player).second)continue;
                    DeepLayout l;l.root=campaign;l.manager_offset=mo;l.direct_player=true;l.direct_player_offset=off;
                    examine(player,l,true);
                    if(std::any_of(out.layouts.begin(),out.layouts.end(),[&](const DeepLayout& x){return x.root.rva==campaign.rva&&x.stable;}))break;
                }
            }
        }
    }
    out.reads=b.calls;out.limited=out.limited||b.limited||b.variants_limited||out.players_examined>=max_players||out.layouts.size()>=max_layouts;
    const auto stable=std::count_if(out.layouts.begin(),out.layouts.end(),[](const DeepLayout& l){return l.stable;});
    if(std::any_of(out.layouts.begin(),out.layouts.end(),[](const DeepLayout& l){return l.stable&&reference_layout(l);}))
        out.status="Known Steam layout independently rediscovered with moral-event evidence and three matching samples. Other candidates may alias the same observed data.";
    else if(stable==1)out.status="One candidate with moral-event identifier evidence and three matching samples; developer review required.";
    else if(stable>1)out.status="Multiple stable candidate layouts; ambiguous, do not choose offsets automatically.";
    else if(!out.campaigns.empty())out.status="Known campaign structure located, but no stable nonempty moral-event ledger candidate. More evidence may be needed.";
    else out.status="No recognized campaign structure in searched code-linked roots. No compatibility conclusion.";
    return out;
}
std::string deep_report(const DeepResult& r){
    std::ostringstream s;s<<"\n=== EXTENDED OFFSET DISCOVERY (READ ONLY) ===\n";
    if(!r.performed){s<<"Not attempted because loaded module identity or readable code could not be verified.\n";return s.str();}
    s<<"Relaxed RIP-relative root candidates: "<<r.loose_roots<<"\n"
      <<"Root candidates inspected: "<<r.roots_examined<<"\n"
      <<"Recognized campaign layout candidates: "<<r.campaigns.size()<<"\n"
      <<"Player/ledger probes: "<<r.players_examined<<"\n"
      <<"Bounded object read requests: "<<r.reads<<"\n"
      <<"Search scope: root members 0x0..0x800, manager members 0x0..0x400, vtable slots 0x0..0xC00 (narrower for external tables), player ledger pointer 0x0..0x4000; entry strides 16/24/32, 16/32-bit capacity and count.\n";
    if(r.limited)s<<"Search limit reached; additional candidates may be omitted.\n";
    for(const auto& c:r.campaigns)s<<"  Root RVA "<<hex(c.rva)<<", level pointer offset "<<hex(c.level_offset)
        <<", level string length/data offsets "<<hex(c.level_string.length)<<"/"<<hex(c.level_string.data)
        <<", relaxed references "<<c.references<<", example code RVA "<<hex(c.first_code_rva)<<"\n";
    if(r.layouts.empty())s<<"No nonempty moral-event ledger candidate with identifier evidence found.\n";
    for(const auto& l:r.layouts){
        const auto& v=l.ledger;
        s<<"  Candidate root "<<hex(l.root.rva)<<", level "<<hex(l.root.level_offset)<<", manager "<<hex(l.manager_offset);
        if(l.direct_player)s<<", direct player pointer offset "<<hex(l.direct_player_offset);
        else s<<", getter slot "<<hex(l.vtable_slot)<<", getter RVA "<<hex(l.getter_rva);
        s<<"\n    Ledger data pointer offset "<<hex(v.data_offset)<<", capacity/count offsets relative to data pointer "
          <<hex(v.cap_offset)<<"/"<<hex(v.count_offset)<<", field width "<<v.width*8<<" bits\n"
          <<"    Entry stride "<<hex(v.stride)<<", points offset "<<hex(v.points_offset)<<", comment pointer offset "<<hex(v.comment_offset)
          <<", comment string length/data offsets "<<hex(v.comment_string.length)<<"/"<<hex(v.comment_string.data)<<"\n"
          <<"    Moral-event identifier evidence="<<(l.event_evidence?"YES":"NO")<<", known catalog match="<<(l.catalog_evidence?"YES":"NO")<<", matches reference offsets="<<(reference_layout(l)?"YES":"NO")<<", stable three samples="<<(l.stable?"YES":"NO")<<"\n";
    }
    s<<"Extended assessment: "<<r.status<<"\n"
      <<"Heuristic search only; no arbitrary heap scan, raw executable bytes, actual event identifiers, chapter names, scores or absolute addresses are reported.\n";
    return s.str();
}
}
