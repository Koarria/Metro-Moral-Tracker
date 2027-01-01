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
    // The test reader supplies a single matching live reference, then an
    // unreadable, partially mismatching and finally valid reference again.
    // No disk identity, timestamp, PE layout or storefront enters the decision.
    for(const auto& selected:signatures){
        auto reader=[&](uintptr_t rva,void* out,size_t n){
            if(rva!=selected.first||n!=selected.second.size())return false;
            std::copy(selected.second.begin(),selected.second.end(),
                      static_cast<unsigned char*>(out));
            return true;
        };
        assert(matches_live_reference(reader));
        assert(!matches_live_reference([&](uintptr_t rva,void* out,size_t n){
            if(!reader(rva,out,n))return false;
            static_cast<unsigned char*>(out)[n-1]^=1;
            return true;
        }));
        assert(!matches_live_reference([&](uintptr_t rva,void* out,size_t n){
            reader(rva,out,n);
            return false;
        }));
        assert(matches_live_reference(reader));
    }
#ifdef EXPECT_METRO_NAME
    assert(process_name_supported());
#else
    assert(!process_name_supported());
#endif
    assert(!live_reference_available());
    assert(!live_reference_available()); // failure is not permanently cached
    std::cout<<"Process name, live reference, unreadable memory and retry checks passed\n";
}
