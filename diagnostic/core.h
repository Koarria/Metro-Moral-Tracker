#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace metrodiag {
using Bytes = std::vector<std::uint8_t>;
inline constexpr std::uint64_t max_file_size = 128ull * 1024 * 1024;
struct Candidate {
    std::uint32_t target = 0;
    std::uint32_t forms = 0;
    std::uint64_t hits = 0;
    std::vector<std::uint32_t> examples;
};
struct SignatureResult {
    std::uint32_t reference_rva = 0;
    bool exact = false;
    std::uint64_t masked_hits = 0;
};
struct SectionRange {
    std::uint32_t rva=0, size=0;
    bool executable=false, writable=false;
};
struct Result {
    bool valid = false;
    std::string error;
    std::uint16_t machine = 0;
    std::uint32_t timestamp = 0;
    std::uint32_t image_size = 0;
    std::uint32_t text_rva = 0;
    std::uint32_t text_size = 0;
    std::uint32_t text_raw_size = 0;
    bool reference_root_writable = false;
    bool import_table_valid = false;
    bool candidates_limited = false;
    std::vector<std::string> imports;
    std::vector<SectionRange> sections;
    std::vector<SignatureResult> signatures;
    std::vector<Candidate> candidates;
};
Result analyze(const Bytes& data);
unsigned form_count(std::uint32_t mask);
std::string report(const Bytes& data, const std::string& sha256, const Result& result);
}
