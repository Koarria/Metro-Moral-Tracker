#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <unknwn.h>
#include <cwchar>
#include <mutex>
#include "tracker.h"
#include "hotkeys_win.h"
#include "game_identity.h"
#include "renderer.h"
#include "diagnostic.h"

using CreateFn = HRESULT (WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
static std::once_flag inputInit,runtimeInit;
static CreateFn original=nullptr;
static HMODULE self=nullptr;

static DWORD WINAPI tracker_thread(void*) { DIAG("Tracker worker entered"); tracker_run(); DIAG("Tracker worker returned"); return 0; }
static DWORD WINAPI runtime_thread(void*) {
    // The disk EXE may have different storefront packaging. Only wait for
    // the same live code reference that already guards the tracker. This is
    // on a background worker; the system DirectInput call is never delayed.
    // Retry while the game initializes; never start hooks after a failed check.
    DIAG("Runtime worker entered; waiting for live reference");
    constexpr ULONGLONG waitLimitMs=300000;
    const auto start=GetTickCount64();
    while(!game_identity::live_reference_available()){
        if(GetTickCount64()-start>=waitLimitMs){DIAG("Live reference wait timed out; no hooks installed");return 0;}
        Sleep(500);
    }
    DIAG("Live reference ready");
    try {
#ifdef METRO_CRASH_DIAGNOSTIC
        diagnostic::modules(self);
#endif
        DIAG("Settings and renderer configuration: begin");
        renderer_configure(load_settings(self));
        DIAG("Settings and renderer configuration: returned");
        DIAG("DXGI startup: begin");
        [[maybe_unused]] const bool hooks=start_dxgi_hooks();
        DIAG(hooks?"DXGI startup: returned with hook or factory success":"DXGI startup: returned without hook or factory success");
        DIAG("DXGI fallback probes: begin");
        probe_dxgi_hooks();
        DIAG("DXGI fallback probes: returned");
        DIAG("Tracker worker creation: begin");
        HANDLE worker=CreateThread(nullptr,0,tracker_thread,nullptr,0,nullptr);
        if(worker){CloseHandle(worker);DIAG("Tracker worker creation: success");}
        else {DIAG_CODE("Tracker worker creation: failed",GetLastError());}
    } catch(...) {DIAG("Runtime worker: C++ exception caught");}
    return 0;
}
static void initialize_input() {
    wchar_t path[MAX_PATH]{};
    DIAG("System DirectInput resolution: begin");
    UINT len=GetSystemDirectoryW(path,MAX_PATH);
    if(!len || len>=MAX_PATH-13){DIAG("System directory resolution: failed");return;}
    wcscat_s(path,L"\\dinput8.dll");
    DIAG("System dinput8 LoadLibrary: begin");
    HMODULE system=LoadLibraryW(path);
    if(!system){DIAG_CODE("System dinput8 LoadLibrary: failed",GetLastError());return;}
    if(system==self){DIAG("System dinput8 resolved to proxy; rejected");return;}
    DIAG("System dinput8 LoadLibrary: returned");
    original=reinterpret_cast<CreateFn>(GetProcAddress(system,"DirectInput8Create"));
    DIAG(original?"DirectInput8Create system export resolved":"DirectInput8Create system export missing");
}
static void initialize_runtime() {
    if(!game_identity::process_name_supported())return;
    DIAG("Runtime startup: supported executable basename");
    HMODULE pinned=nullptr;
    if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&runtime_thread),&pinned)){
        DIAG("Proxy pin succeeded; runtime worker creation: begin");
        HANDLE worker=CreateThread(nullptr,0,runtime_thread,nullptr,0,nullptr);
        if(worker){CloseHandle(worker);DIAG("Runtime worker creation: success");}
        else {DIAG_CODE("Runtime worker creation: failed",GetLastError());}
    }else {DIAG_CODE("Proxy pin failed",GetLastError());}
}
extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE h,DWORD v,REFIID iid,LPVOID* out,LPUNKNOWN outer) {
#ifdef METRO_CRASH_DIAGNOSTIC
    if(game_identity::process_name_supported())diagnostic::start(self);
#endif
    DIAG_FIRST("DirectInput forwarding entry");
    try{std::call_once(inputInit,initialize_input);}
    catch(...){DIAG("DirectInput initialization: C++ exception");return E_FAIL;}
    if(!original){DIAG("DirectInput forwarding unavailable");return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);}
    // A mod startup failure must not prevent the original DirectInput call.
    try{std::call_once(runtimeInit,initialize_runtime);}catch(...){DIAG("Runtime initialization: C++ exception caught");}
    DIAG_FIRST("Original DirectInput8Create call: begin");
    const auto hr=original(h,v,iid,out,outer);
    DIAG_FIRST_CODE("Original DirectInput8Create call: returned (HRESULT)",hr);
    return hr;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH)self=h;
    return TRUE;
}
