#include "core.h"
#include "../ingame/src/layout.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

using namespace metrodiag;
static void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
static void put16(Bytes& b,std::size_t p,std::uint16_t v){b.at(p)=std::uint8_t(v);b.at(p+1)=std::uint8_t(v>>8);}
static void put32(Bytes& b,std::size_t p,std::uint32_t v){
    for(unsigned i=0;i<4;++i)b.at(p+i)=std::uint8_t(v>>(i*8));
}
static void put_string(Bytes& b,std::size_t p,const std::string& v){
    for(std::size_t i=0;i<v.size();++i)b.at(p+i)=std::uint8_t(v[i]);
}
constexpr std::size_t pe=0x80,opt=pe+24,tab=opt+240,text_raw=0x400;
struct Fixture {
    Bytes b;
    std::uint32_t data_rva, data_raw;
    Fixture(std::uint32_t text_size,std::uint32_t root_page):
        b(std::size_t(text_raw)+text_size+0x1000),data_rva(root_page),data_raw(static_cast<std::uint32_t>(text_raw)+text_size) {
        b[0]='M'; b[1]='Z'; put32(b,0x3c,static_cast<std::uint32_t>(pe));
        put32(b,pe,0x00004550);put16(b,pe+4,0x8664);put16(b,pe+6,2);
        put16(b,pe+20,240);put16(b,pe+22,0x22);
        put16(b,opt,0x20b);put32(b,opt+56,data_rva+0x1000);put32(b,opt+108,16);
        put_string(b,tab,".text");put32(b,tab+8,text_size);put32(b,tab+12,0x1000);
        put32(b,tab+16,text_size);put32(b,tab+20,static_cast<std::uint32_t>(text_raw));put32(b,tab+36,0x60000020);
        put_string(b,tab+40,".data");put32(b,tab+48,0x1000);put32(b,tab+52,data_rva);
        put32(b,tab+56,0x1000);put32(b,tab+60,data_raw);put32(b,tab+76,0xc0000040);
    }
    void pattern(std::size_t index,std::uint32_t at,std::uint32_t root){
        const auto& sig=signatures[index].second;
        auto raw=text_raw+at-0x1000;
        std::copy(sig.begin(),sig.end(),b.begin()+static_cast<std::ptrdiff_t>(raw));
        const auto disp=static_cast<std::uint32_t>(static_cast<std::int64_t>(root)-at-7);
        put32(b,raw+3,disp);
    }
    void imports() {
        put32(b,opt+120,data_rva+0x200);put32(b,opt+124,60);
        put32(b,data_raw+0x200+12,data_rva+0x300);
        put32(b,data_raw+0x214+12,data_rva+0x340);
        put_string(b,data_raw+0x300,"DINPUT8.dll");
        put_string(b,data_raw+0x340,"steam_api64.dll");
    }
};
int main(){
    try {
        Fixture shifted(0x1000,0x3000);
        shifted.pattern(0,0x1020,0x3100);
        shifted.pattern(1,0x1060,0x3100);
        shifted.pattern(6,0x10a0,0x3100); // same shape as 0, not a third distinct shape
        shifted.pattern(2,0x10e0,0x3200);
        shifted.pattern(3,0x1120,0x1200); // executable, not accepted as global root
        shifted.imports();
        auto r=analyze(shifted.b);
        check(r.valid&&r.import_table_valid,"valid PE or imports");
        check(r.imports.size()==2&&r.imports[0]=="dinput8.dll"&&r.imports[1]=="steam_api64.dll","import allowlist");
        check(r.candidates.size()==2,"writable targets only");
        check(r.candidates[0].target==0x3100&&r.candidates[0].hits==3&&form_count(r.candidates[0].forms)==2,"grouped relocated signatures");
        check(r.candidates[1].target==0x3200&&r.candidates[1].hits==1,"second group");
        check(std::none_of(r.signatures.begin(),r.signatures.end(),[](auto& s){return s.exact;}),"shifted signatures not exact");
        const auto txt=report(shifted.b,std::string(64,'a'),r);
        check(txt.find("Target 0x3100")!=std::string::npos&&txt.find("does not establish runtime compatibility")!=std::string::npos,"useful cautious report");
        // Negative signed displacement, .data earlier than .text.
        Fixture negative(0x1000,0x3000);
        put32(negative.b,tab+12,0x4000);put32(negative.b,opt+56,0x5000);
        negative.pattern(0,0x1020,0x3100); // raw placement; fix displacement for actual .text RVA
        put32(negative.b,text_raw+0x20+3,static_cast<std::uint32_t>(std::int64_t(0x3100)-0x4020-7));
        r=analyze(negative.b);
        check(r.valid&&r.candidates.size()==1&&r.candidates[0].target==0x3100,"negative RIP displacement");
        Fixture reference(static_cast<std::uint32_t>(textSize),0xFBD000);
        for(std::size_t i=0;i<std::size(signatures);++i)
            reference.pattern(i,static_cast<std::uint32_t>(signatures[i].first),0xFBD820);
        r=analyze(reference.b);
        check(r.valid&&r.reference_root_writable&&r.text_rva==textRva&&r.text_size==textSize,"reference layout");
        check(r.signatures.size()==7&&std::all_of(r.signatures.begin(),r.signatures.end(),[](auto& s){return s.exact;}),"all seven expected signatures");
        check(r.candidates.size()==1&&r.candidates[0].target==0xFBD820&&r.candidates[0].hits==7&&form_count(r.candidates[0].forms)==6,"exact grouped evidence");
        // Malformed input should fail closed, not throw or read outside the buffer.
        check(!analyze({}).valid,"empty file");
        auto bad=shifted.b;put16(bad,pe+4,0x14c);check(!analyze(bad).valid,"32-bit rejection");
        bad=shifted.b;put16(bad,opt,0x10b);check(!analyze(bad).valid,"wrong optional header");
        bad=shifted.b;put16(bad,pe+22,0x2022);check(!analyze(bad).valid,"DLL rejection");
        bad=shifted.b;put32(bad,tab+20,0xffffffff);check(!analyze(bad).valid,"invalid raw offset");
        bad=shifted.b;put32(bad,tab+52,0x1000);check(!analyze(bad).valid,"overlap");
        bad=shifted.b;bad.resize(0x100);check(!analyze(bad).valid,"truncated section table");
        bad=shifted.b;put32(bad,opt+120,0xffffffff);r=analyze(bad);check(r.valid&&!r.import_table_valid,"invalid import RVA handled");
        std::cout<<"Static PE parser, exact and relocated patterns, negative displacement, imports, and malformed inputs passed.\n";
        return 0;
    } catch (const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
