#pragma once
#include <string_view>

namespace game_identity {
inline constexpr std::string_view expected_hash =
    "8b16746b2786ea3de533c8aec6fddb96de72633ef0b4234f6eb0eed1509adb31";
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
