#pragma once
#include <string_view>
#include <array>
#include <algorithm>
#include "layout.h"

namespace game_identity {
inline bool supported_name(std::wstring_view path) noexcept {
    const auto slash=path.find_last_of(L"\\/");
    if(slash!=std::wstring_view::npos) path.remove_prefix(slash+1);
    constexpr std::wstring_view name=L"metro.exe";
    if(path.size()!=name.size()) return false;
    for(std::size_t i=0;i<name.size();++i){
        auto c=path[i];
        if(c>=L'A'&&c<=L'Z') c+=L'a'-L'A';
        if(c!=name[i])return false;
    }
    return true;
}
// The existing runtime reference check is independent of the file on disk.
template<class Read> bool matches_live_reference(Read&& read) {
    for(const auto& sig:signatures){
        std::array<unsigned char,32> bytes{};
        if(sig.second.empty()||sig.second.size()>bytes.size())continue;
        if(read(sig.first,bytes.data(),sig.second.size())&&
           std::equal(sig.second.begin(),sig.second.end(),bytes.begin()))return true;
    }
    return false;
}
bool process_name_supported() noexcept;
bool live_reference_available() noexcept;
}
