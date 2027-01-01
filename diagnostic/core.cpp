#include "core.h"
#include "../ingame/src/game_identity.h"
#include "../ingame/src/layout.h"
#include <algorithm>
#include <array>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace metrodiag {
namespace {
constexpr std::uint32_t reference_root = 0xFBD820;
constexpr std::string_view requester_hash = "506e96bef28d0f8f64e682ae0a7d64d8c7164e367154fc5ad4c8cc02871b8cf7";
constexpr std::size_t max_targets = 4096;
constexpr std::size_t max_examples = 6;
constexpr std::size_t max_report_targets = 16;

std::uint16_t u16(const Bytes& b, std::size_t p) {
    if (p > b.size() || b.size() - p < 2) throw std::runtime_error("Truncated PE structure.");
    return static_cast<std::uint16_t>(b[p] | (std::uint16_t(b[p+1]) << 8));
}
std::uint32_t u32(const Bytes& b, std::size_t p) {
    if (p > b.size() || b.size() - p < 4) throw std::runtime_error("Truncated PE structure.");
    return std::uint32_t(b[p]) | (std::uint32_t(b[p+1]) << 8) |
           (std::uint32_t(b[p+2]) << 16) | (std::uint32_t(b[p+3]) << 24);
}
std::string hex(std::uint32_t v) {
    std::ostringstream s; s << "0x" << std::uppercase << std::hex << v; return s.str();
}
std::string ascii_lower(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return s;
}
struct Section {
    std::string name;
    std::uint32_t va, vs, raw, size, flags;
    std::uint64_t mapped_end() const { return std::uint64_t(va) + std::max(vs, size); }
    bool exec() const { return (flags & 0x20000000u) != 0; }
    bool writable() const { return (flags & 0x80000000u) != 0; }
};
struct Image {
    const Bytes& data;
    std::uint32_t size = 0, import_rva = 0, import_size = 0;
    std::vector<Section> sections;
    const Section* section(std::uint32_t rva, std::uint32_t n) const {
        for (const auto& s : sections)
            if (rva >= s.va && std::uint64_t(rva) + n <= s.mapped_end()) return &s;
        return nullptr;
    }
    std::optional<std::size_t> offset(std::uint32_t rva, std::uint32_t n) const {
        const auto* s = section(rva,n);
        if (!s || std::uint64_t(rva-s->va)+n > s->size) return {};
        return std::size_t(s->raw) + (rva-s->va);
    }
    bool writable(std::uint32_t rva) const {
        const auto* s = section(rva,8);
        return s && s->writable() && !s->exec();
    }
};
Image parse(const Bytes& b, Result& r) {
    if (b.size() < 64 || b[0] != 'M' || b[1] != 'Z') throw std::runtime_error("Not a Windows executable.");
    const auto pe = std::size_t(u32(b,0x3c));
    if (pe > b.size() || b.size()-pe < 24 || u32(b,pe) != 0x00004550u) throw std::runtime_error("Invalid PE header.");
    r.machine = u16(b,pe+4);
    if (r.machine != 0x8664) throw std::runtime_error("Not a 64-bit x86-64 executable. Check that you selected Last Light Redux, not the original Last Light.");
    const auto count = u16(b,pe+6);
    r.timestamp = u32(b,pe+8);
    const auto opt_size = u16(b,pe+20);
    const auto opt = pe+24;
    if (opt_size < 112 || opt_size > b.size()-opt || u16(b,opt) != 0x20b) throw std::runtime_error("Invalid PE32+ optional header.");
    if ((u16(b,pe+22) & 0x2000u) != 0) throw std::runtime_error("The selected file is a DLL, not the game executable.");
    if (!count || count > 96) throw std::runtime_error("Invalid section count.");
    Image img{b,0,0,0,{}};
    img.size = r.image_size = u32(b,opt+56);
    if (!img.size) throw std::runtime_error("Invalid image size.");
    if (u32(b,opt+108) >= 2 && opt_size >= 128) {
        img.import_rva=u32(b,opt+120); img.import_size=u32(b,opt+124);
    }
    const auto tab = opt+opt_size;
    if (tab > b.size() || std::uint64_t(count)*40 > b.size()-tab) throw std::runtime_error("Truncated section table.");
    for (std::size_t i=0;i<count;++i) {
        const auto h=tab+i*40;
        std::string name;
        for (std::size_t n=0;n<8 && b[h+n];++n)
            name.push_back(b[h+n]>=32 && b[h+n]<=126 ? char(b[h+n]) : '?');
        Section s{name,u32(b,h+12),u32(b,h+8),u32(b,h+20),u32(b,h+16),u32(b,h+36)};
        if (s.mapped_end()>img.size || (s.size && (s.raw>b.size() || s.size>b.size()-s.raw)))
            throw std::runtime_error("Section exceeds the file or image.");
        for (const auto& old:img.sections) {
            if (s.mapped_end()>s.va && old.mapped_end()>old.va && s.va<old.mapped_end() && old.va<s.mapped_end())
                throw std::runtime_error("Overlapping virtual sections.");
            if (s.size && old.size && std::uint64_t(s.raw)<std::uint64_t(old.raw)+old.size && std::uint64_t(old.raw)<std::uint64_t(s.raw)+s.size)
                throw std::runtime_error("Overlapping file sections.");
        }
        if (name==".text") { r.text_rva=s.va; r.text_size=s.vs; r.text_raw_size=s.size; }
        r.sections.push_back({s.va, s.vs ? s.vs : s.size, s.exec(), s.writable()});
        img.sections.push_back(std::move(s));
    }
    return img;
}
bool read_imports(const Image& img, Result& out) {
    // Report only a fixed list of relevant dependency names, never arbitrary strings from the file.
    constexpr std::array<std::string_view,8> known{
        "dinput8.dll","d3d11.dll","dxgi.dll","steam_api64.dll","steam_api.dll",
        "galaxy64.dll","galaxy.dll","eossdk-win64-shipping.dll"};
    if (!img.import_rva && !img.import_size) return true;
    if (!img.import_rva || img.import_size<20) return false;
    const std::uint32_t max=std::min<std::uint32_t>(img.import_size/20,1024);
    for (std::uint32_t i=0;i<max;++i) {
        const std::uint64_t rva=std::uint64_t(img.import_rva)+i*20u;
        if (rva>std::numeric_limits<std::uint32_t>::max()) return false;
        auto at=img.offset(static_cast<std::uint32_t>(rva),20);
        if (!at) return false;
        bool allzero=true;
        for (unsigned j=0;j<20;++j) if (img.data[*at+j]) allzero=false;
        if (allzero) return true;
        const auto n=u32(img.data,*at+12);
        if (!n) return false;
        std::string name; bool ended=false;
        for (std::uint32_t j=0;j<128;++j) {
            if (std::uint64_t(n)+j>std::numeric_limits<std::uint32_t>::max()) return false;
            auto off=img.offset(n+j,1);
            if (!off) return false;
            auto c=img.data[*off];
            if (!c) { ended=true; break; }
            if (c<32 || c>126) return false;
            name.push_back(char(c));
        }
        if (!ended) return false;
        name=ascii_lower(std::move(name));
        if (std::find(known.begin(),known.end(),name)!=known.end() &&
            std::find(out.imports.begin(),out.imports.end(),name)==out.imports.end())
            out.imports.push_back(name);
    }
    return false;
}
struct Pattern { Bytes bytes; std::uint64_t hits=0; };
bool matches(const Bytes& data, std::size_t at, const Bytes& pattern) {
    return std::equal(pattern.begin(),pattern.begin()+3,data.begin()+static_cast<std::ptrdiff_t>(at)) &&
           std::equal(pattern.begin()+7,pattern.end(),data.begin()+static_cast<std::ptrdiff_t>(at+7));
}
void scan(const Image& img, Result& r) {
    std::vector<Pattern> patterns;
    std::vector<std::size_t> forms;
    for (const auto& sig : signatures) {
        auto at=img.offset(static_cast<std::uint32_t>(sig.first),static_cast<std::uint32_t>(sig.second.size()));
        const auto* ref_section=img.section(static_cast<std::uint32_t>(sig.first),static_cast<std::uint32_t>(sig.second.size()));
        bool exact=at && ref_section && ref_section->exec() && std::equal(sig.second.begin(),sig.second.end(),img.data.begin()+static_cast<std::ptrdiff_t>(*at));
        r.signatures.push_back({static_cast<std::uint32_t>(sig.first),exact,0});
        Bytes pattern(sig.second.begin(),sig.second.end());
        std::fill(pattern.begin()+3,pattern.begin()+7,std::uint8_t{0});
        auto it=std::find_if(patterns.begin(),patterns.end(),[&](const Pattern& p){return p.bytes==pattern;});
        if (it==patterns.end()) { forms.push_back(patterns.size()); patterns.push_back({std::move(pattern),0}); }
        else forms.push_back(static_cast<std::size_t>(it-patterns.begin()));
    }
    std::map<std::uint32_t,Candidate> candidates;
    for (const auto& s:img.sections) {
        if (!s.exec() || s.size<14) continue;
        const std::size_t end=std::size_t(s.raw)+s.size;
        for (std::size_t pos=s.raw;pos<=end-14;++pos) {
            if (img.data[pos]!=0x48 || img.data[pos+1]!=0x8b ||
                (img.data[pos+2]!=0x05 && img.data[pos+2]!=0x0d)) continue;
            for (std::size_t i=0;i<patterns.size();++i) {
                auto& p=patterns[i];
                if (p.bytes.size()>end-pos || !matches(img.data,pos,p.bytes)) continue;
                ++p.hits;
                const auto raw_disp=u32(img.data,pos+3);
                const auto disp=raw_disp<0x80000000u ? std::int64_t(raw_disp) : std::int64_t(raw_disp)-0x100000000ll;
                const auto code=std::uint64_t(s.va)+(pos-s.raw);
                const auto target=static_cast<std::int64_t>(code)+7+disp;
                if (target<0 || target>std::numeric_limits<std::uint32_t>::max() || !img.writable(static_cast<std::uint32_t>(target))) continue;
                const auto key=static_cast<std::uint32_t>(target);
                auto it=candidates.find(key);
                if (it==candidates.end()) {
                    if (candidates.size()>=max_targets) {r.candidates_limited=true; continue;}
                    it=candidates.emplace(key,Candidate{key,0,0,{}}).first;
                }
                auto& c=it->second;
                c.forms |= (1u<<i); ++c.hits;
                if (c.examples.size()<max_examples) c.examples.push_back(static_cast<std::uint32_t>(code));
            }
        }
    }
    for (std::size_t i=0;i<forms.size();++i) r.signatures[i].masked_hits=patterns[forms[i]].hits;
    for (auto& pair:candidates) r.candidates.push_back(std::move(pair.second));
    std::sort(r.candidates.begin(),r.candidates.end(),[](const Candidate& a,const Candidate& b){
        if (form_count(a.forms)!=form_count(b.forms)) return form_count(a.forms)>form_count(b.forms);
        if (a.hits!=b.hits) return a.hits>b.hits;
        return a.target<b.target;
    });
}
}
unsigned form_count(std::uint32_t mask) {
    unsigned n=0; while(mask){n+=mask&1u; mask>>=1;} return n;
}
Result analyze(const Bytes& data) {
    Result r;
    try {
        if (data.size()>max_file_size) throw std::runtime_error("File exceeds the diagnostic size limit.");
        auto img=parse(data,r);
        r.reference_root_writable=img.writable(reference_root);
        r.import_table_valid=read_imports(img,r);
        scan(img,r);
        r.valid=true;
    } catch (const std::exception& e) {r.valid=false; r.error=e.what();}
    return r;
}
std::string report(const Bytes& data,const std::string& sha256,const Result& r) {
    const bool steam=sha256==game_identity::expected_hash;
    const bool requested=sha256==requester_hash;
    std::ostringstream s;
    s << "Metro: Last Light Redux - Compatibility diagnostic v1.1.0\n"
      << "Read-only on-disk analysis (runtime results follow separately).\n"
      << "This report contains no installation path, account data, save data or executable bytes.\n\n"
      << "File size (bytes): " << data.size() << "\nSHA-256: " << sha256 << "\n"
      << "Matches tested Steam executable: " << (steam?"YES":"NO") << "\n"
      << "Matches Epic hash supplied in initial request (not independently verified): " << (requested?"YES":"NO") << "\n"
      << "PE machine: " << hex(r.machine) << "\nValid x64 executable: " << (r.valid?"YES":"NO") << "\n";
    if (!r.valid) {s << "Reason: " << r.error << "\n";return s.str();}
    s << "PE timestamp (raw header value): " << hex(r.timestamp) << "\n"
      << "Image size: " << hex(r.image_size) << "\n"
      << ".text RVA: " << hex(r.text_rva) << "\n"
      << ".text virtual size: " << hex(r.text_size) << "\n"
      << ".text raw size: " << hex(r.text_raw_size) << "\n"
      << "Matches reference .text range: " << (r.text_rva==textRva && r.text_size==textSize?"YES":"NO") << "\n"
      << "Reference root RVA " << hex(reference_root) << " in writable non-executable section: " << (r.reference_root_writable?"YES":"NO") << "\n\n"
      << "Relevant static imports (indicators, not proof of storefront):\n";
    for (const auto& name:r.imports) s << "  " << name << "\n";
    if (r.imports.empty()) s << "  None from the known list.\n";
    if (!r.import_table_valid) s << "  Import table incomplete or invalid; indicators may be missing.\n";
    s << "\nLevel/root reference signatures (relative displacement ignored only in masked search):\n";
    unsigned exact=0;
    for (const auto& sig:r.signatures) {
        exact+=sig.exact?1u:0u;
        s << "  Reference " << hex(sig.reference_rva) << ": exact=" << (sig.exact?"YES":"NO")
          << ", masked pattern matches=" << sig.masked_hits << "\n";
    }
    s << "Exact reference signatures: " << exact << "/" << r.signatures.size() << "\n"
      << "Candidate root RVAs (writable non-executable targets only; static matches are not proof):\n";
    if (r.candidates.empty()) s << "  No on-disk candidate found. Code may only be available in the running game.\n";
    for (std::size_t i=0;i<std::min(r.candidates.size(),max_report_targets);++i) {
        const auto& c=r.candidates[i];
        s << "  Target " << hex(c.target) << ": hits=" << c.hits << ", distinct pattern shapes=" << form_count(c.forms) << ", code RVAs=";
        for (std::size_t j=0;j<c.examples.size();++j) s << (j?", ":"") << hex(c.examples[j]);
        s << "\n";
    }
    if (r.candidates.size()>max_report_targets || r.candidates_limited) s << "  Candidate list bounded; additional candidates omitted.\n";
    s << "\nOn-disk assessment: ";
    if (steam) s << "Known Steam build.";
    else if (exact==r.signatures.size() && r.reference_root_writable && r.text_rva==textRva && r.text_size==textSize)
        s << "Reference code locations match, but full runtime layout and behavior remain unverified.";
    else if (!r.candidates.empty()) s << "Potential alternate root location(s); the developer must investigate.";
    else s << "No reliable static reference match; further analysis is needed.";
    s << "\nThe on-disk scan alone does not establish runtime compatibility.\n";
    return s.str();
}
}
