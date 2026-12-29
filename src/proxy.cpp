#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <unknwn.h>
#include <cwchar>
#include <mutex>
#include <atomic>
#include "renderer_dx12.h"
#include "diagnostics.h"
#include "hotkeys_win.h"
#include "tracker_win.h"

namespace {
using CreateFn=HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
std::once_flag input_init;
std::atomic<bool> overlay_started{false};
CreateFn original=nullptr;
HMODULE self=nullptr;
bool is_exodus(){
    wchar_t file[32768]{};DWORD n=GetModuleFileNameW(nullptr,file,32768);
    if(!n||n>=32768)return false;
    const auto* name=wcsrchr(file,L'\\');
    return _wcsicmp(name?name+1:file,L"MetroExodus.exe")==0;
}
DWORD WINAPI probe_thread(void*){probe_dx12_hooks();return 0;}
void initialize_overlay(){
    if(!is_exodus())return;
    HMODULE pinned=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
             reinterpret_cast<LPCWSTR>(&initialize_overlay),&pinned))return;
    const auto settings=load_settings(self);
    diagnostic_init(self);
    diagnostic("Metro Exodus DX12 M04 gestartet.");
    renderer_configure(settings);
    tracker_start();
    if(start_dxgi_hooks()){
        HANDLE t=CreateThread(nullptr,0,probe_thread,nullptr,0,nullptr);
        if(t)CloseHandle(t);
    }else diagnostic("DXGI Hook-Initialisierung fehlgeschlagen.");
}
void initialize_overlay_once(){
    bool expected=false;
    // Never make the game wait for the loader-started worker, which may be
    // acquiring the loader lock itself. The first caller owns initialization.
    if(overlay_started.compare_exchange_strong(expected,true))initialize_overlay();
}
DWORD WINAPI early_worker(void*){
    // Thread starts after loader notifications finish; no waiting in DllMain.
    // The exported DirectInput call is a synchronous fallback below.
    try{initialize_overlay_once();}catch(...){}
    return 0;
}
void initialize_input(){
    wchar_t path[MAX_PATH]{};
    UINT n=GetSystemDirectoryW(path,MAX_PATH);
    if(!n||n>=MAX_PATH-13)return;
    wcscat_s(path,L"\\dinput8.dll");
    HMODULE sys=LoadLibraryW(path);
    if(sys&&sys!=self)original=reinterpret_cast<CreateFn>(GetProcAddress(sys,"DirectInput8Create"));
}
}
extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE h,DWORD v,REFIID iid,LPVOID* out,LPUNKNOWN outer){
    try{
        std::call_once(input_init,initialize_input);
        if(original)initialize_overlay_once();
    }catch(...){}
    if(!original)return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
    return original(h,v,iid,out,outer);
}
BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        self=dll;
        // Only schedule a worker. No DXGI/COM calls and no waiting under loader lock.
        // Needed because Exodus may create its renderer before asking for input.
        if(is_exodus()){
            HANDLE t=CreateThread(nullptr,0,early_worker,nullptr,0,nullptr);
            if(t)CloseHandle(t);
        }
    }
    return TRUE;
}
