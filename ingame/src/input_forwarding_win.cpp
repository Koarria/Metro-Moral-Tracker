#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <objbase.h>
#include <wrl/client.h>
#include <cwchar>
#include "input_forwarding.h"
using Microsoft::WRL::ComPtr;

namespace input_forwarding {
namespace {
bool owned_executable(FARPROC proc,HMODULE system,HMODULE proxy,const char* label) noexcept {
    HMODULE owner=nullptr;
    if(!proc){
        DIAG(label);
        return false;
    }
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(proc),&owner)){
        DIAG("DirectInput export owner: unknown; rejected");
        return false;
    }
    if(owner==proxy){DIAG("DirectInput export owner: our proxy; rejected");return false;}
    if(owner!=system){DIAG("DirectInput export owner: different module; rejected");return false;}
    MEMORY_BASIC_INFORMATION region{};
    if(!VirtualQuery(reinterpret_cast<const void*>(proc),&region,sizeof(region))||
       region.AllocationBase!=system||region.State!=MEM_COMMIT||region.Type!=MEM_IMAGE||
       (region.Protect&PAGE_GUARD)){
        DIAG("DirectInput export is not executable system-image memory; rejected");
        return false;
    }
    const auto p=region.Protect&0xff;
    if(p!=PAGE_EXECUTE&&p!=PAGE_EXECUTE_READ&&p!=PAGE_EXECUTE_READWRITE&&p!=PAGE_EXECUTE_WRITECOPY){
        DIAG("DirectInput export has non-executable protection; rejected");
        return false;
    }
    DIAG("DirectInput export owner and executable system-image memory verified");
    return true;
}
template<class Interface>
HRESULT create_initialized(IClassFactory* factory,HINSTANCE h,DWORD version,REFIID iid,LPVOID* out) {
    ComPtr<Interface> obj;
    DIAG_LIMIT("DirectInput alternate: CreateInstance begin",8);
    const auto created=factory->CreateInstance(nullptr,iid,reinterpret_cast<void**>(obj.GetAddressOf()));
    DIAG_LIMIT_CODE("DirectInput alternate: CreateInstance returned (HRESULT)",created,8);
    if(FAILED(created))return created;
    if(!obj)return E_UNEXPECTED;
    DIAG_LIMIT("DirectInput alternate: Initialize begin",8);
    const auto initialized=obj->Initialize(h,version);
    DIAG_LIMIT_CODE("DirectInput alternate: Initialize returned (HRESULT)",initialized,8);
    if(FAILED(initialized))return initialized;
    *out=obj.Detach();  // real, initialized interface; transfer one reference
    return DI_OK;
}
}
void SystemInput::resolve(HMODULE proxy) noexcept {
    DIAG("System DirectInput resolution: begin");
    wchar_t path[MAX_PATH]{},actual[MAX_PATH]{};
    const UINT len=GetSystemDirectoryW(path,MAX_PATH);
    if(!len||len>=MAX_PATH-13){DIAG("System directory resolution: failed");return;}
    wcscat_s(path,L"\\dinput8.dll");
    DIAG("System dinput8 LoadLibraryEx: begin");
    HMODULE sys=LoadLibraryExW(path,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!sys){DIAG_CODE("System dinput8 LoadLibraryEx: failed",GetLastError());return;}
    DIAG("System dinput8 LoadLibraryEx: returned");
    const auto n=GetModuleFileNameW(sys,actual,MAX_PATH);
    if(sys==proxy||!n||n>=MAX_PATH||_wcsicmp(path,actual)!=0){
        DIAG("System DirectInput module identity mismatch; rejected");
        FreeLibrary(sys);
        return;
    }
    module=sys;
    DIAG("System DirectInput module path verified (no path logged)");
    DIAG("Resolve DirectInput8Create export: begin");
    auto proc=GetProcAddress(sys,"DirectInput8Create");
    if(owned_executable(proc,sys,proxy,"DirectInput8Create export missing")){
        original=reinterpret_cast<CreateFn>(proc);
        DIAG("DirectInput8Create system export accepted");
    }
    DIAG("Resolve DllGetClassObject export: begin");
    proc=GetProcAddress(sys,"DllGetClassObject");
    if(owned_executable(proc,sys,proxy,"DllGetClassObject export missing")){
        factory=reinterpret_cast<ClassFn>(proc);
        DIAG("DllGetClassObject system export accepted");
    }
}
void SystemInput::describe_request(DWORD version,REFIID iid,LPUNKNOWN outer) const noexcept {
#ifdef METRO_CRASH_DIAGNOSTIC
    DIAG_LIMIT_CODE("DirectInput requested version",version,8);
    DIAG_LIMIT(IsEqualIID(iid,IID_IDirectInput8W)?"DirectInput requested interface: Unicode":
        IsEqualIID(iid,IID_IDirectInput8A)?"DirectInput requested interface: ANSI":
        "DirectInput requested interface: other",8);
    DIAG_LIMIT(outer?"DirectInput request aggregation: YES":"DirectInput request aggregation: NO",8);
#else
    (void)version;(void)iid;(void)outer;
#endif
}
HRESULT SystemInput::alternate(HINSTANCE h,DWORD version,REFIID iid,LPVOID* out,LPUNKNOWN outer) const {
    DIAG_LIMIT("DirectInput alternate: entered",8);
    describe_request(version,iid,outer);
    if(!out)return E_POINTER;
    *out=nullptr;
    if(!factory)return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
    // Keep the alternate narrow: the game needs ordinary A/W objects. Do
    // not silently emulate aggregation, unknown interfaces or fake success.
    if(outer){DIAG_LIMIT("DirectInput alternate: aggregation unsupported",8);return CLASS_E_NOAGGREGATION;}
    const bool wide=IsEqualIID(iid,IID_IDirectInput8W),ansi=IsEqualIID(iid,IID_IDirectInput8A);
    if(!wide&&!ansi){DIAG_LIMIT("DirectInput alternate: unsupported interface",8);return E_NOINTERFACE;}
    if(!h){DIAG_LIMIT("DirectInput alternate: invalid instance",8);return DIERR_INVALIDPARAM;}
    // For this loader-specific fallback, address the class factory of the
    // already loaded and verified in-process system DLL. Do not alter COM
    // apartment state, registry, the original entry point or other modules.
    // Microsoft recommends CoGetClassObject for general COM clients; the
    // explicit factory path here is narrowly tested for DirectInput itself.
    ComPtr<IClassFactory> classFactory;
    DIAG_LIMIT("DirectInput alternate: DllGetClassObject begin",8);
    const auto hr=factory(CLSID_DirectInput8,IID_IClassFactory,reinterpret_cast<void**>(classFactory.GetAddressOf()));
    DIAG_LIMIT_CODE("DirectInput alternate: DllGetClassObject returned (HRESULT)",hr,8);
    if(FAILED(hr))return hr;
    if(!classFactory)return E_UNEXPECTED;
    return wide?create_initialized<IDirectInput8W>(classFactory.Get(),h,version,iid,out):
        create_initialized<IDirectInput8A>(classFactory.Get(),h,version,iid,out);
}
}
