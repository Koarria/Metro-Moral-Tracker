#pragma once
#include "core.h"
#include <functional>
#include <map>
#include <string>
namespace metrodiag {
using Address=std::uint64_t;
using Reader=std::function<bool(Address,void*,std::size_t)>;
using Pause=std::function<void()>;
struct LooseRoot {
    std::uint32_t rva=0, first_code_rva=0;
    unsigned references=0;
    std::map<std::uint32_t,unsigned> members;
};
struct LooseScan {
    std::map<std::uint32_t,LooseRoot> roots;
    bool limited=false;
};
struct StringLayout {
    std::uint32_t length=12, data=20;
    bool operator==(const StringLayout& b)const{return length==b.length&&data==b.data;}
};
struct LedgerLayout {
    std::uint32_t data_offset=0x1818, cap_offset=8, count_offset=10, width=2;
    std::uint32_t stride=16, points_offset=0, comment_offset=8;
    StringLayout comment_string;
};
struct DeepRoot {
    std::uint32_t rva=0, level_offset=0, first_code_rva=0;
    unsigned references=0;
    StringLayout level_string;
};
struct DeepLayout {
    DeepRoot root;
    std::uint32_t manager_offset=0, vtable_slot=0, getter_rva=0, direct_player_offset=0;
    bool direct_player=false, stable=false, event_evidence=false, catalog_evidence=false;
    LedgerLayout ledger;
};
struct DeepResult {
    unsigned loose_roots=0, roots_examined=0, players_examined=0, reads=0;
    bool limited=false, performed=false;
    std::vector<DeepRoot> campaigns;
    std::vector<DeepLayout> layouts;
    std::string status;
};
void collect_loose_refs(const Result& disk,const std::uint8_t* data,std::size_t size,
                        std::uint32_t start_rva,LooseScan& scan);
Address decode_simple_accessor(const Reader& f,Address pc,Address rcx,Address lo,Address hi);
DeepResult discover_layouts(const Result& disk,Address base,const Reader& reader,
                            const Pause& pause,const LooseScan& loose,const std::vector<Candidate>& exact);
std::string deep_report(const DeepResult& r);
}
