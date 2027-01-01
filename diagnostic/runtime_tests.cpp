#include "runtime_core.h"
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
struct Fixture{
    Result disk;
    Bytes image,heap=Bytes(0x20000);
    std::uint32_t root;
    std::vector<std::pair<Address,Address>> inaccessible;
    Fixture(bool reference):root(reference?0xFBD820u:0x8820u){
        disk.valid=true;disk.machine=0x8664;disk.timestamp=0x12345678;
        disk.text_rva=0x1000;disk.text_size=reference?static_cast<std::uint32_t>(textSize):0x6000;
        disk.image_size=reference?0xFBF000u:0xA000u;
        disk.sections={{disk.text_rva,disk.text_size,true,false},{root&~0xfffu,0x1000,false,true}};
        image.resize(disk.image_size);
        image[0]='M';image[1]='Z';put(image,0x3c,0x80,4);
        put(image,0x80,0x4550,4);put(image,0x84,disk.machine,2);put(image,0x86,2,2);
        put(image,0x88,disk.timestamp,4);put(image,0x94,240,2);put(image,0x98,0x20b,2);put(image,0x98+56,disk.image_size,4);
        for(std::size_t i=0;i<disk.sections.size();++i){
            const auto& s=disk.sections[i];const auto sh=0x98+240+40*i;
            put(image,sh+8,s.size,4);put(image,sh+12,s.rva,4);
            put(image,sh+36,s.executable?0x60000020u:0xc0000040u,4);
        }
        // Known Steam root and level/player layout in entirely synthetic memory.
        put(image,root,heap_base+0x1000,8);
        put(heap,0x1130,heap_base+0x2000,8);
        string_at(0x2000,maps[0].first);
        put(heap,0x1038,heap_base+0x3000,8);put(heap,0x3000,heap_base+0x4000,8);
        put(heap,0x46e0,base+0x2000,8);put(heap,0x3018,heap_base+0x6000,8);
        const std::uint8_t getter[]={0x48,0x8b,0x41,0x18,0xc3}; // mov rax,[rcx+18h]; ret (decoded, not executed)
        std::copy(std::begin(getter),std::end(getter),image.begin()+0x2000);
        put(heap,0x7818,heap_base+0x9000,8);put(heap,0x7820,1,2);put(heap,0x7822,1,2);
        put(heap,0x9000,123,4);put(heap,0x9008,heap_base+0xa000,8);
        string_at(0xa000,"SECRET_COMMENT_MUST_NOT_BE_REPORTED");
    }
    void string_at(std::size_t off,const std::string& str){
        put(heap,off+12,str.size(),2);std::copy(str.begin(),str.end(),heap.begin()+static_cast<std::ptrdiff_t>(off+20));
    }
    void pattern(std::size_t idx,std::uint32_t rva,std::uint32_t target){
        const auto& bytes=signatures[idx].second;std::copy(bytes.begin(),bytes.end(),image.begin()+rva);
        put(image,rva+3,static_cast<std::uint32_t>(std::int64_t(target)-rva-7),4);
    }
    RuntimeResult run(const Pause& pause={}){
        auto reader=[&](Address p,void* out,std::size_t n){
            if(!n||p+n<p)return false;
            for(const auto& [a,b]:inaccessible)if(p<b&&p+n>a)return false;
            const auto read=[&](Address start,const Bytes& v){
                if(p<start||p-start>v.size()||n>v.size()-(p-start))return false;
                std::memcpy(out,v.data()+static_cast<std::size_t>(p-start),n);return true;
            };
            return read(base,image)||read(heap_base,heap);
        };
        return analyze_runtime(disk,base,disk.image_size,reader,pause);
    }
};
}
int main(){
    try{
        Fixture known(true);
        // Same known Steam disk metadata with all-zero static code; live data contains the actual patterns.
        for(std::size_t i=0;i<std::size(signatures);++i)known.pattern(i,static_cast<std::uint32_t>(signatures[i].first),known.root);
        auto r=known.run();
        require(r.module_verified&&r.readable_bytes==r.requested_bytes&&r.exact_count==7,"known live reference");
        require(r.candidates.size()==1&&r.candidates[0].target==known.root&&r.candidates[0].hits==7&&form_count(r.candidates[0].forms)==6,"known root grouping");
        require(r.layouts.size()==1&&r.layouts[0].stable&&r.layouts[0].ledger_entries_valid,"known layout and ledger");
        const auto report=runtime_report(r);
        require(report.find("Exact live reference signatures: 7/7")!=std::string::npos,"report reference count");
        require(report.find("SECRET_COMMENT")==std::string::npos&&report.find("2034/")==std::string::npos&&
                report.find("0x20000")==std::string::npos,"report redaction");
        Fixture shifted(false);
        shifted.pattern(0,0x1800,shifted.root);
        shifted.pattern(1,0x2ff8,shifted.root); // pattern crosses page boundary
        shifted.pattern(6,0x3100,shifted.root);
        shifted.pattern(4,0x3200,0x2100); // target executable, reject
        r=shifted.run();
        require(r.module_verified&&r.exact_count==0&&r.candidates.size()==1&&r.candidates[0].hits==3&&
                r.layouts[0].stable,"relocated signatures and layout");
        shifted.inaccessible.push_back({base+0x3000,base+0x4000});
        r=shifted.run();
        require(r.readable_bytes==r.requested_bytes-4096&&r.candidates.size()==1&&r.candidates[0].hits==1&&
                r.layouts[0].stable,"unreadable page and cross-page exclusion");
        shifted.inaccessible.clear();
        // Empty ledger is not proof that entries can be read.
        put(shifted.heap,0x7818,0,8);put(shifted.heap,0x7820,0,2);put(shifted.heap,0x7822,0,2);
        r=shifted.run();require(r.layouts[0].stable&&!r.layouts[0].ledger_entries_valid,"empty ledger explicitly not tested");
        require(runtime_report(r).find("EMPTY / NOT TESTED")!=std::string::npos,"empty ledger report");
        // Header count exceeds capacity.
        put(shifted.heap,0x7820,1,2);put(shifted.heap,0x7822,2,2);
        r=shifted.run();require(!r.layouts[0].stable&&!r.layouts[0].ledger_header_valid,"malformed ledger");
        // Unknown chapter must gate all further heap/pointer reads.
        shifted.string_at(0x2000,"not-a-campaign-chapter");
        r=shifted.run();require(!r.layouts[0].stable&&!r.layouts[0].level_recognized&&!r.layouts[0].player_resolved,"unknown level rejected");
        shifted.string_at(0x2000,maps[0].first);
        put(shifted.heap,0x7818,heap_base+0x9000,8);put(shifted.heap,0x7822,1,2);
        put(shifted.heap,0x9000,100001,4);
        r=shifted.run();require(!r.layouts[0].stable&&r.layouts[0].ledger_header_valid&&r.layouts[0].ledger_nonempty&&!r.layouts[0].ledger_entries_valid,"invalid entries not confused with empty ledger");
        put(shifted.heap,0x9000,123,4);
        // Change values on each resample: a matching pointer alone is insufficient.
        std::uint32_t points=123;
        r=shifted.run([&]{put(shifted.heap,0x9000,++points,4);});
        require(!r.layouts[0].stable&&r.layouts[0].ledger_entries_valid,"unstable samples rejected");
        // Invalid getter code must not execute or be guessed.
        shifted.image[0x2000]=0xcc;
        r=shifted.run();require(!r.layouts[0].player_resolved&&!r.layouts[0].stable,"unknown accessor rejected");
        shifted.image[0x2000]=0x48;
        // A runtime image different from disk must not be scanned.
        shifted.image[0x88]^=1;
        r=shifted.run();require(!r.module_verified&&r.signatures.empty(),"mismatched PE header");
        shifted.image[0x88]^=1;shifted.inaccessible.push_back({base+0x1000,base+0x7000});
        r=shifted.run();require(r.module_verified&&r.readable_bytes==0&&r.candidates.empty(),"fully inaccessible code");
        std::cout<<"Runtime tests passed: known/shifted code, private report, unreadable pages, invalid/empty/unstable ledger, bad getter and module identity.\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
