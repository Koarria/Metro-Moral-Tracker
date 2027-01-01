#pragma once
#include "deep_core.h"
#include <functional>
#include <string>
namespace metrodiag {
struct LayoutCheck {
    std::uint32_t root_rva=0;
    bool readable_root=false, level_recognized=false, player_resolved=false;
    bool ledger_header_valid=false, ledger_entries_valid=false, ledger_nonempty=false, stable=false;
};
struct RuntimeResult {
    bool module_verified=false;
    bool scan_limited=false;
    std::uint64_t requested_bytes=0, readable_bytes=0;
    unsigned exact_count=0;
    std::vector<SignatureResult> signatures;
    std::vector<Candidate> candidates;
    std::vector<LayoutCheck> layouts;
    DeepResult deep;
    std::string status;
};
RuntimeResult analyze_runtime(const Result& disk,Address base,std::uint32_t module_size,
                              const Reader& read,const Pause& pause);
std::string runtime_report(const RuntimeResult& r);
}
