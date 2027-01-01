#include "graphics_core.h"
#include <algorithm>
#include <array>
#include <string_view>
namespace metrodiag {
namespace {
std::uint16_t u16(const std::uint8_t* b){return static_cast<std::uint16_t>(b[0]|(std::uint16_t(b[1])<<8));}
std::uint32_t u32(const std::uint8_t* b){return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);}
}
const char* export_status(ExportStatus s){
    switch(s){case ExportStatus::present:return "PRESENT";case ExportStatus::forwarded:return "FORWARDED";case ExportStatus::not_found:return "NOT FOUND";default:return "UNKNOWN";}
}
std::vector<ExportProbe> probe_exports(Address base,std::uint32_t size,const Reader& f,const std::vector<std::string>& names){
    std::vector<ExportProbe> out;
    for(const auto& n:names)out.push_back({n,ExportStatus::unknown});
    if(names.empty()||size<64||base<0x10000||base>=0x0000800000000000ull||size>0x0000800000000000ull-base)return out;
    auto read=[&](std::uint64_t rva,void* data,std::size_t n){return n&&rva<size&&n<=size-rva&&f(base+rva,data,n);};
    std::array<std::uint8_t,64> mz{};
    if(!read(0,mz.data(),mz.size())||mz[0]!='M'||mz[1]!='Z')return out;
    auto pe=u32(mz.data()+0x3c);
    std::array<std::uint8_t,144> h{};
    if(!read(pe,h.data(),h.size())||u32(h.data())!=0x4550||u16(h.data()+4)!=0x8664||
       u16(h.data()+20)<120||u16(h.data()+24)!=0x20b||u32(h.data()+80)!=size||u32(h.data()+132)<1)return out;
    auto er=u32(h.data()+136),es=u32(h.data()+140);
    if(!er&&!es){for(auto& x:out)x.status=ExportStatus::not_found;return out;}
    if(!er||es<40||std::uint64_t(er)+es>size)return out;
    std::array<std::uint8_t,40> e{};
    if(!read(er,e.data(),e.size()))return out;
    auto nf=u32(e.data()+20),nn=u32(e.data()+24),fr=u32(e.data()+28),nr=u32(e.data()+32),orr=u32(e.data()+36);
    if(!nf||nn>65536||nf>65536||nn>nf||!fr||(!nr&&nn)||(!orr&&nn))return out;
    if(!nn){for(auto& x:out)x.status=ExportStatus::not_found;return out;}
    Bytes functions(std::size_t(nf)*4),named(std::size_t(nn)*4),ordinals(std::size_t(nn)*2);
    if(!read(fr,functions.data(),functions.size())||!read(nr,named.data(),named.size())||!read(orr,ordinals.data(),ordinals.size()))return out;
    bool complete=true;
    // PE export names are sorted. A bounded name scan is sufficient for the fixed API allowlist.
    for(std::size_t i=0;i<nn;++i){
        auto name_rva=u32(named.data()+i*4);auto ord=u16(ordinals.data()+i*2);
        if(name_rva>=size||ord>=nf){complete=false;continue;}
        std::array<char,128> name{};
        const auto n=std::min<std::size_t>(name.size(),size-name_rva);
        if(!read(name_rva,name.data(),n)){complete=false;continue;}
        const auto end=std::find(name.begin(),name.begin()+static_cast<std::ptrdiff_t>(n),'\0');
        if(end==name.begin()+static_cast<std::ptrdiff_t>(n)){complete=false;continue;}
        // Never expose arbitrary module/export names in the report.
        for(auto& x:out)if(x.name==std::string_view(name.data(),static_cast<std::size_t>(end-name.begin()))){
            const auto target=u32(functions.data()+ord*4u);
            if(!target||target>=size){complete=false;continue;}
            x.status=target>=er&&std::uint64_t(target)<std::uint64_t(er)+es?ExportStatus::forwarded:ExportStatus::present;
        }
    }
    if(complete)for(auto& x:out)if(x.status==ExportStatus::unknown)x.status=ExportStatus::not_found;
    return out;
}
}
