#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <unknwn.h>
#include <cwchar>
#include <mutex>
#include "tracker.h"
#include "diagnostics.h"
#include "hotkeys_win.h"
static DWORD WINAPI tracker_thread(void*) { tracker_run(); return 0; }

using CreateFn = HRESULT (WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
static std::once_flag init;
static CreateFn original = nullptr;
static HMODULE self = nullptr;
void start_renderer_probe(const hotkeys::Settings& settings);
static DWORD WINAPI probe(void*) {
    const auto settings=load_settings(self);
    DIAG_EVENT("Settings HUD key=%d hints key=%d position=%d",settings.keys.hud,settings.keys.hints,static_cast<int>(settings.position));
    start_renderer_probe(settings);
    HANDLE worker=CreateThread(nullptr,0,tracker_thread,nullptr,0,nullptr);
    if(worker) CloseHandle(worker);
    else DIAG_EVENT("Tracker thread creation failed error=%lu",GetLastError());
    return 0;
}
static void initialize() {
    wchar_t path[MAX_PATH]{};
    UINT len=GetSystemDirectoryW(path,MAX_PATH);
    if(!len || len>=MAX_PATH-13) return;
    wcscat_s(path,L"\\dinput8.dll");
    HMODULE system=LoadLibraryW(path);
    if(!system || system==self) return;
    original=reinterpret_cast<CreateFn>(GetProcAddress(system,"DirectInput8Create"));
    if(!original) return;
    // Pin proxy before starting a worker that executes its code.
    HMODULE pinned=nullptr;
    if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&probe),&pinned)) {
#ifdef METRO_DIAGNOSTICS
        diag::start(self);
#endif
        HANDLE t=CreateThread(nullptr,0,probe,nullptr,0,nullptr);
        if(t) CloseHandle(t);
        else DIAG_EVENT("Probe thread creation failed error=%lu",GetLastError());
    }
}
extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE h,DWORD v,REFIID iid,LPVOID* out,LPUNKNOWN outer) {
    std::call_once(init,initialize);
    if(!original) return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
    return original(h,v,iid,out,outer);
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) self=h;
    return TRUE;
}
