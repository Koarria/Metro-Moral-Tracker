#pragma once
#include <string_view>

namespace game_identity {
inline constexpr std::string_view expected_hash =
    "506e96bef28d0f8f64e682ae0a7d64d8c7164e367154fc5ad4c8cc02871b8cf7";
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
inline bool authorized(std::wstring_view path,std::string_view digest) noexcept {
    return supported_name(path)&&digest==expected_hash;
}
bool process_name_supported() noexcept;
bool current_process_supported() noexcept;
}
