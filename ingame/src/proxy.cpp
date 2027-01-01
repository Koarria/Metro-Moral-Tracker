#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <unknwn.h>
#include <cwchar>
#include <mutex>
#include "tracker.h"
#include "hotkeys_win.h"
#include "game_identity.h"
#include "renderer.h"

using CreateFn = HRESULT (WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
static std::once_flag inputInit,runtimeInit;
static CreateFn original=nullptr;
static HMODULE self=nullptr;

static DWORD WINAPI tracker_thread(void*) { tracker_run(); return 0; }
static DWORD WINAPI runtime_thread(void*) {
    // The disk EXE may have different storefront packaging. Only wait for
    // the same live code reference that already guards the tracker. This is
    // on a background worker; the system DirectInput call is never delayed.
    // Retry while the game initializes; never start hooks after a failed check.
    constexpr ULONGLONG waitLimitMs=300000;
    const auto start=GetTickCount64();
    while(!game_identity::live_reference_available()){
        if(GetTickCount64()-start>=waitLimitMs)return 0;
        Sleep(500);
    }
    try {
        renderer_configure(load_settings(self));
        start_dxgi_hooks();
        probe_dxgi_hooks();
        HANDLE worker=CreateThread(nullptr,0,tracker_thread,nullptr,0,nullptr);
        if(worker)CloseHandle(worker);
    } catch(...) {}
    return 0;
}
static void initialize_input() {
    wchar_t path[MAX_PATH]{};
    UINT len=GetSystemDirectoryW(path,MAX_PATH);
    if(!len || len>=MAX_PATH-13)return;
    wcscat_s(path,L"\\dinput8.dll");
    HMODULE system=LoadLibraryW(path);
    if(!system||system==self)return;
    original=reinterpret_cast<CreateFn>(GetProcAddress(system,"DirectInput8Create"));
}
static void initialize_runtime() {
    if(!game_identity::process_name_supported())return;
    HMODULE pinned=nullptr;
    if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&runtime_thread),&pinned)){
        HANDLE worker=CreateThread(nullptr,0,runtime_thread,nullptr,0,nullptr);
        if(worker)CloseHandle(worker);
    }
}
extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE h,DWORD v,REFIID iid,LPVOID* out,LPUNKNOWN outer) {
    try{std::call_once(inputInit,initialize_input);}
    catch(...){return E_FAIL;}
    if(!original)return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
    // A mod startup failure must not prevent the original DirectInput call.
    try{std::call_once(runtimeInit,initialize_runtime);}catch(...){}
    return original(h,v,iid,out,outer);
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH)self=h;
    return TRUE;
}
