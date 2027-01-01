#include "runtime_core.h"
#include "graphics_core.h"
#include "../ingame/src/layout.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <stdexcept>
using namespace metrodiag;
namespace {
void require(bool v,const char* why){if(!v)throw std::runtime_error(why);}
constexpr Address base=0x140000000ull, heap_base=0x200000000ull;
void put(Bytes& b,std::size_t p,std::uint64_t n,unsigned width){
    for(unsigned i=0;i<width;++i)b.at(p+i)=static_cast<std::uint8_t>(n>>(i*8));
}
struct Shifted{
    Result disk;Bytes image=Bytes(0x10000),heap=Bytes(0x30000);
    static constexpr std::uint32_t root=0xB820,level_off=0x1B8,manager_off=0xA8,slot=0x748,player_off=0x58,ledger_off=0x1988;
    static constexpr std::size_t root_obj=0x1000,level=0x3000,manager=0x4000,player=0x6000,entries=0xC000,c1=0xD000,c2=0xD100;
    Shifted(){
        disk.valid=true;disk.machine=0x8664;disk.timestamp=0x12345678;
        disk.text_rva=0x1000;disk.text_size=0x8000;disk.image_size=static_cast<std::uint32_t>(image.size());
        disk.sections={{0x1000,0x8000,true,false},{0xA000,0x5000,false,true}};
        image[0]='M';image[1]='Z';put(image,0x3c,0x80,4);
        put(image,0x80,0x4550,4);put(image,0x84,disk.machine,2);put(image,0x86,2,2);
        put(image,0x88,disk.timestamp,4);put(image,0x94,240,2);put(image,0x98,0x20b,2);put(image,0x98+56,disk.image_size,4);
        for(std::size_t i=0;i<disk.sections.size();++i){
            const auto& s=disk.sections[i];const auto sh=0x98+240+40*i;
            put(image,sh+8,s.size,4);put(image,sh+12,s.rva,4);
            put(image,sh+36,s.executable?0x60000020u:0xc0000040u,4);
        }
        // Independent instruction shape: R10 (not the Steam signature register), level offset also changed.
        reference(0x1800,root,level_off);
        reference(0x1840,0xB900,level_off); // distractor without a campaign object
        put(image,root,heap_base+root_obj,8);put(image,0xB900,heap_base+0x18000,8);
        put(heap,root_obj+level_off,heap_base+level,8);
        string_at(level,maps[0].first,16,24);
        put(heap,root_obj+manager_off,heap_base+manager,8);
        put(heap,manager,base+0xC000,8);put(image,0xC000+slot,base+0x2100,8);
        const std::uint8_t getter[]={0x48,0x8b,0x41,0x58,0xc3};
        std::copy(std::begin(getter),std::end(getter),image.begin()+0x2100);
        put(heap,manager+player_off,heap_base+player,8);
        // Alternate vector layout: count and capacity are 32-bit and reversed, 24-byte entries.
        put(heap,player+ledger_off,heap_base+entries,8);put(heap,player+ledger_off+8,2,4);put(heap,player+ledger_off+12,6,4);
        put(heap,entries+4,1,4);put(heap,entries+16,heap_base+c1,8);
        put(heap,entries+24+4,3,4);put(heap,entries+24+16,heap_base+c2,8);
        string_at(c1,"karma_l00_1_guitar_use",16,28);string_at(c2,"karma_l00_1_cripple_talk",16,28);
    }
    void reference(std::size_t at,std::uint32_t target,std::uint32_t member){
        const std::uint8_t code[]={0x4c,0x8b,0x15,0,0,0,0,0x90,0x49,0x8b,0x82,0,0,0,0};
        std::copy(std::begin(code),std::end(code),image.begin()+static_cast<std::ptrdiff_t>(at));
        put(image,at+3,static_cast<std::uint32_t>(std::int64_t(target)-static_cast<std::int64_t>(at)-7),4);
        put(image,at+11,member,4);
    }
    void string_at(std::size_t p,const std::string& str,std::uint32_t length,std::uint32_t data){
        put(heap,p+length,str.size(),2);std::copy(str.begin(),str.end(),heap.begin()+static_cast<std::ptrdiff_t>(p+data));
    }
    RuntimeResult run(const Pause& pause={}){
        Reader read=[&](Address p,void* out,std::size_t n){
            const auto from=[&](Address start,const Bytes& b){if(p<start||p-start>b.size()||n>b.size()-(p-start))return false;
                std::memcpy(out,b.data()+static_cast<std::size_t>(p-start),n);return true;};
            return from(base,image)||from(heap_base,heap);
        };
        return analyze_runtime(disk,base,disk.image_size,read,pause);
    }
};
bool shifted_layout(const DeepLayout& l,bool direct){
    const auto& v=l.ledger;
    return l.root.rva==Shifted::root&&l.root.level_offset==Shifted::level_off&&l.root.level_string==StringLayout{16,24}&&
        l.manager_offset==Shifted::manager_off&&l.direct_player==direct&&
        (direct?l.direct_player_offset==Shifted::player_off:l.vtable_slot==Shifted::slot&&l.getter_rva==0x2100)&&
        v.data_offset==Shifted::ledger_off&&v.cap_offset==12&&v.count_offset==8&&v.width==4&&
        v.stride==24&&v.points_offset==4&&v.comment_offset==16&&v.comment_string==StringLayout{16,28};
}
void export_test(){
    Bytes image(0x4000);
    image[0]='M';image[1]='Z';put(image,0x3c,0x80,4);put(image,0x80,0x4550,4);put(image,0x84,0x8664,2);
    put(image,0x94,240,2);put(image,0x98,0x20b,2);put(image,0x98+56,image.size(),4);put(image,0x98+108,16,4);
    put(image,0x98+112,0x1000,4);put(image,0x98+116,0x200,4);
    put(image,0x1000+20,2,4);put(image,0x1000+24,2,4);put(image,0x1000+28,0x1028,4);
    put(image,0x1000+32,0x1030,4);put(image,0x1000+36,0x1038,4);
    put(image,0x1028,0x2000,4);put(image,0x102c,0x1180,4);
    put(image,0x1030,0x1040,4);put(image,0x1034,0x1080,4);put(image,0x1038,0,2);put(image,0x103a,1,2);
    const std::string a="CreateDXGIFactory",b="CreateDXGIFactory1";
    std::copy(a.begin(),a.end(),image.begin()+0x1040);std::copy(b.begin(),b.end(),image.begin()+0x1080);
    Reader reader=[&](Address at,void* out,std::size_t n){if(at<base||at-base>image.size()||n>image.size()-(at-base))return false;
        std::memcpy(out,image.data()+static_cast<std::size_t>(at-base),n);return true;};
    auto r=probe_exports(base,static_cast<std::uint32_t>(image.size()),reader,{a,b,"CreateDXGIFactory2"});
    require(r.size()==3&&r[0].status==ExportStatus::present&&r[1].status==ExportStatus::forwarded&&r[2].status==ExportStatus::not_found,"normal/forwarded/missing export");
    put(image,0x103a,100,2);
    r=probe_exports(base,static_cast<std::uint32_t>(image.size()),reader,{a,b,"CreateDXGIFactory2"});
    require(r[0].status==ExportStatus::present&&r[1].status==ExportStatus::unknown&&r[2].status==ExportStatus::unknown,"malformed export is not false absence");
}
}
int main(){
    try{
        Shifted f;
        auto r=f.run();
        require(r.module_verified&&r.exact_count==0&&r.candidates.empty()&&r.deep.loose_roots==2,"relaxed scan distinct from reference patterns");
        require(r.deep.campaigns.size()==1&&r.deep.campaigns[0].rva==Shifted::root,"real campaign separated from distractor");
        require(std::any_of(r.deep.layouts.begin(),r.deep.layouts.end(),[](const auto& l){return shifted_layout(l,false)&&l.stable&&l.catalog_evidence;}),"shifted root, chapter, manager, getter, string, vector, entry offsets rediscovered");
        auto text=runtime_report(r);
        require(text.find("karma_l00")==std::string::npos&&text.find("2034/")==std::string::npos&&text.find("0x200000000")==std::string::npos,"no event IDs/chapter/absolute addresses");
        f.image[0x2100]=0xcc; // unsupported accessor must not execute; direct pointer fallback
        r=f.run();
        require(std::any_of(r.deep.layouts.begin(),r.deep.layouts.end(),[](const auto& l){return shifted_layout(l,true)&&l.stable;}),"changed accessor, direct player pointer fallback");
        f.image[0x2100]=0x48;
        // Real-looking vector but no moral-event prefix: no alternative layout should be confirmed.
        f.string_at(Shifted::c1,"unrelated_vector_record",16,28);f.string_at(Shifted::c2,"not_a_moral_record",16,28);
        r=f.run();require(r.deep.layouts.empty(),"unrelated vectors rejected");
        f.string_at(Shifted::c1,"karma_l00_1_guitar_use",16,28);f.string_at(Shifted::c2,"karma_l00_1_cripple_talk",16,28);
        auto points=1u;
        r=f.run([&]{put(f.heap,Shifted::entries+4,++points,4);});
        require(!r.deep.layouts.empty()&&std::none_of(r.deep.layouts.begin(),r.deep.layouts.end(),[](const auto& l){return l.stable;}),"changing records reject stability");
        put(f.heap,Shifted::player+Shifted::ledger_off+8,0,4);
        r=f.run();require(r.deep.layouts.empty(),"empty vector cannot prove alternative ledger");
        export_test();
        std::cout<<"Extended tests passed: relaxed register/offset references, shifted campaign/player/getter/ledger/string/entry layouts, direct pointer fallback, event evidence, instability, empty vectors and PE graphics exports.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
