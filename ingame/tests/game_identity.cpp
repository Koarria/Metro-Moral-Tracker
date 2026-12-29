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
    assert(authorized(L"metro.exe",expected_hash));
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
