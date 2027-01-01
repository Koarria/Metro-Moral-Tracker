#include "game_identity.h"
#include <cassert>
#include <iostream>
using namespace game_identity;
int main(){
    assert(supported_name(L"metro.exe"));
    assert(supported_name(L"C:\\Games\\Metro Last Light Redux\\METRO.EXE"));
    assert(!supported_name(L"MetroExodus.exe"));
    assert(!supported_name(L"metro.exe.bak"));
    assert(!supported_name(L""));
    // This isolated test build is intentionally Epic-only. The ordinary Steam release is unchanged.
    constexpr std::string_view epic_hash="506e96bef28d0f8f64e682ae0a7d64d8c7164e367154fc5ad4c8cc02871b8cf7";
    constexpr std::string_view steam_hash="8b16746b2786ea3de533c8aec6fddb96de72633ef0b4234f6eb0eed1509adb31";
    static_assert(expected_hash==epic_hash);
    assert(authorized(L"metro.exe",epic_hash));
    assert(authorized(L"C:\\Games\\Metro Last Light Redux\\METRO.EXE",epic_hash));
    assert(!authorized(L"metro.exe",steam_hash));
    assert(!authorized(L"MetroLL.exe",epic_hash));
    assert(!authorized(L"MetroExodus.exe",epic_hash));
    assert(!authorized(L"other.exe",expected_hash));
    assert(!authorized(L"metro.exe",""));
    assert(!authorized(L"metro.exe","0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
#ifdef EXPECT_METRO_NAME
    assert(process_name_supported());
#else
    assert(!process_name_supported());
#endif
    assert(!current_process_supported());
    assert(!current_process_supported()); // stable result
    std::cout<<"Executable authorization passed\n";
}
