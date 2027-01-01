#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "game_identity.h"

namespace game_identity {
bool process_name_supported() noexcept {
    wchar_t path[32768]{};
    const DWORD n=GetModuleFileNameW(nullptr,path,32768);
    return n&&n<32768&&supported_name({path,n});
}
bool live_reference_available() noexcept {
    const auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if(!base)return false;
    return matches_live_reference([base](uintptr_t rva,void* out,size_t size){
        // Do not probe a different allocation if an incompatible host image
        // is smaller than the expected reference RVAs.
        const auto address=base+rva;
        MEMORY_BASIC_INFORMATION region{};
        if(!VirtualQuery(reinterpret_cast<const void*>(address),&region,sizeof(region))||
           reinterpret_cast<uintptr_t>(region.AllocationBase)!=base||
           region.State!=MEM_COMMIT||(region.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
        const auto offset=address-reinterpret_cast<uintptr_t>(region.BaseAddress);
        if(offset>region.RegionSize||size>region.RegionSize-offset)return false;
        SIZE_T got=0;
        return ReadProcessMemory(GetCurrentProcess(),
            reinterpret_cast<const void*>(address),out,size,&got)&&got==size;
    });
}
}
