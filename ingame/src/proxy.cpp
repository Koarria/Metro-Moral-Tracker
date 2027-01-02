#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <unknwn.h>
#include <cwchar>
#include <mutex>
#include <atomic>
#include "tracker.h"
#include "hotkeys_win.h"
#include "game_identity.h"
#include "renderer.h"
#include "diagnostic.h"
#include "input_forwarding.h"
#ifdef METRO_SAFE_HOOK_STARTUP
#include "startup_window.h"
#endif

static std::once_flag inputInit;
static std::atomic<bool> runtimeScheduled{false};
static input_forwarding::SystemInput systemInput;
static HMODULE self=nullptr;

static DWORD WINAPI tracker_thread(void*) { DIAG("Tracker worker entered"); tracker_run(); DIAG("Tracker worker returned"); return 0; }
static DWORD WINAPI runtime_thread(void*) {
    // The disk EXE may have different storefront packaging. Only wait for
    // the same live code reference that already guards the tracker. This is
    // on a background worker; the system DirectInput call is never delayed.
    // Retry while the game initializes; never start hooks after a failed check.
    DIAG("Runtime worker entered; waiting for live reference");
#ifdef METRO_SAFE_HOOK_STARTUP
    // The worker is launched only AFTER a successful original DirectInput
    // call. Require a stable visible own-process window as well as live code.
    DIAG("Safe startup: outermost DirectInput succeeded; waiting for live reference and stable game window");
    constexpr ULONGLONG limit=300000;
    const auto start=GetTickCount64();
    startup_window::Stability stable;
#ifdef METRO_CRASH_DIAGNOSTIC
    bool referenceSeen=false,windowSeen=false;
#endif
    for(;;){
        const bool reference=game_identity::live_reference_available();
#ifdef METRO_CRASH_DIAGNOSTIC
        if(reference&&!referenceSeen){referenceSeen=true;DIAG("Safe startup: live reference observed");}
#endif
        const auto window=reference?startup_window::find():nullptr;
#ifdef METRO_CRASH_DIAGNOSTIC
        if(window&&!windowSeen){windowSeen=true;DIAG("Safe startup: eligible game window observed");}
#endif
        if(stable.observe(window,GetTickCount64()))break;
        if(GetTickCount64()-start>=limit){
            DIAG("Safe startup: readiness timeout; no hooks installed");
            return 0;
        }
        Sleep(250);
    }
    DIAG("Safe startup: live reference and stable game window ready");
#else
    constexpr ULONGLONG waitLimitMs=300000;
    const auto start=GetTickCount64();
    while(!game_identity::live_reference_available()){
        if(GetTickCount64()-start>=waitLimitMs){DIAG("Live reference wait timed out; no hooks installed");return 0;}
        Sleep(500);
    }
    DIAG("Live reference ready");
#endif
    try {
#ifdef METRO_CRASH_DIAGNOSTIC
        diagnostic::modules(self);
#endif
        DIAG("Settings and renderer configuration: begin");
        renderer_configure(load_settings(self));
        DIAG("Settings and renderer configuration: returned");
        DIAG("DXGI startup: begin");
        [[maybe_unused]] const bool hooks=start_dxgi_hooks();
        DIAG(hooks?"DXGI startup: MinHook initialization succeeded":"DXGI startup: initialization failed");
#ifdef METRO_SAFE_HOOK_STARTUP
        if(!hooks){DIAG("Safe startup: MinHook initialization failed; no probes or overlay");return 0;}
#endif
        DIAG("DXGI fallback probes: begin");
        probe_dxgi_hooks();
        DIAG("DXGI fallback probes: returned");
#ifdef METRO_SAFE_HOOK_STARTUP
        if(!activate_dxgi_hooks()){DIAG("Safe startup: no complete hook activation; HUD disabled");return 0;}
#endif
        DIAG("Tracker worker creation: begin");
        HANDLE worker=CreateThread(nullptr,0,tracker_thread,nullptr,0,nullptr);
        if(worker){CloseHandle(worker);DIAG("Tracker worker creation: success");}
        else {DIAG_CODE("Tracker worker creation: failed",GetLastError());}
#if defined(METRO_SAFE_HOOK_STARTUP) && defined(METRO_CRASH_DIAGNOSTIC)
        // Bounded summaries make a running game without a visible HUD useful
        // diagnostically as well. This does not read or modify game data.
        for(const auto delay:{5000u,10000u,15000u,30000u}){
            Sleep(delay);
            report_dxgi_status();
        }
#endif
    } catch(...) {DIAG("Runtime worker: C++ exception caught");}
    return 0;
}
static void initialize_input(){
#ifdef METRO_CRASH_DIAGNOSTIC
    diagnostic::modules(self);
#endif
    systemInput.resolve(self);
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
    const bool outermost=input_forwarding::stage==input_forwarding::Stage::idle;
    HRESULT hr=E_FAIL;
    try{
        hr=input_forwarding::dispatch(
            [&]{
#ifdef METRO_CRASH_DIAGNOSTIC
                if(game_identity::process_name_supported())diagnostic::start(self);
#endif
                DIAG_FIRST("DirectInput forwarding entry");
                std::call_once(inputInit,initialize_input);
                return systemInput.route();
            },
            [&]{
#ifdef METRO_CRASH_DIAGNOSTIC
                systemInput.describe_request(v,iid,outer);
#endif
                return systemInput.original(h,v,iid,out,outer);
            },
            [&]{return systemInput.alternate(h,v,iid,out,outer);});
    }catch(...){DIAG_LIMIT("DirectInput forwarding: C++ exception caught",8);return E_FAIL;}
    // Only the outermost call is allowed to start the runtime, after the
    // full input call chain returns success. Nested calls never start hooks.
    if(outermost&&SUCCEEDED(hr)&&out&&*out){
        DIAG_FIRST("Outermost DirectInput call succeeded with a real object; runtime may start");
        // Do not wait on a once_flag during runtime scheduling: a callback
        // made by that path must still be able to forward input normally.
        if(!runtimeScheduled.exchange(true,std::memory_order_acq_rel)){
            try{initialize_runtime();}catch(...){DIAG("Runtime initialization: C++ exception caught");}
        }
    }else if(outermost){DIAG_LIMIT_CODE("Outermost DirectInput call did not produce an object; runtime deferred (HRESULT)",hr,8);}
    return hr;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH)self=h;
    return TRUE;
}
