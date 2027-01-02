#pragma once
#include <windows.h>
#include <unknwn.h>
#include "diagnostic.h"

namespace input_forwarding {
using CreateFn=HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
using ClassFn=HRESULT(WINAPI*)(REFCLSID,REFIID,LPVOID*);
enum class Route { unavailable, primary, alternate };
enum class Stage { idle, resolving, primary, alternate };
// Per-thread: a different thread may make a legitimate concurrent call.
inline thread_local Stage stage=Stage::idle;
#ifdef METRO_CRASH_DIAGNOSTIC
inline thread_local unsigned blockedDuringResolution=0;
inline thread_local unsigned blockedDuringAlternate=0;
#endif
struct StageGuard {
    Stage previous;
    explicit StageGuard(Stage value) noexcept:previous(stage){stage=value;}
    ~StageGuard(){stage=previous;}
};

// Identical dispatcher used by the exported proxy and regression tests.
// The guard spans resolution as well as both invocation routes, and is
// unwound even on a C++ exception. Do not retry an ordinary returned error.
template<class Resolve,class Primary,class Alternate>
HRESULT dispatch(Resolve&& resolve,Primary&& primary,Alternate&& alternate) {
    if(stage==Stage::resolving){
        // No logging here: the resolver might itself be inside the logger
        // or call_once. Report the blocked reentry when resolution finishes.
#ifdef METRO_CRASH_DIAGNOSTIC
        ++blockedDuringResolution;
#endif
        return E_UNEXPECTED;
    }
    if(stage==Stage::alternate){
#ifdef METRO_CRASH_DIAGNOSTIC
        ++blockedDuringAlternate;
#endif
        return E_UNEXPECTED;
    }
    if(stage==Stage::primary){
        StageGuard guard(Stage::alternate);
        DIAG_LIMIT("DirectInput recursive entry detected; using alternate object creation",8);
        const auto hr=alternate();
        DIAG_LIMIT_CODE("DirectInput recursive entry: alternate returned (HRESULT)",hr,8);
#ifdef METRO_CRASH_DIAGNOSTIC
        if(blockedDuringAlternate){DIAG_LIMIT_CODE("DirectInput alternate reentry blocked (count)",blockedDuringAlternate,8);blockedDuringAlternate=0;}
#endif
        return hr;
    }
    StageGuard guard(Stage::resolving);
#ifdef METRO_CRASH_DIAGNOSTIC
    blockedDuringResolution=0;
    blockedDuringAlternate=0;
#endif
    const auto route=resolve();
#ifdef METRO_CRASH_DIAGNOSTIC
    if(blockedDuringResolution){DIAG_LIMIT_CODE("DirectInput resolution reentry blocked (count)",blockedDuringResolution,8);}
#endif
    if(route==Route::unavailable)return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);
    if(route==Route::alternate){
        stage=Stage::alternate;
        DIAG_LIMIT("DirectInput primary unavailable; using alternate object creation",8);
        const auto hr=alternate();
        DIAG_LIMIT_CODE("DirectInput alternate top-level returned (HRESULT)",hr,8);
#ifdef METRO_CRASH_DIAGNOSTIC
        if(blockedDuringAlternate){DIAG_LIMIT_CODE("DirectInput alternate reentry blocked (count)",blockedDuringAlternate,8);}
#endif
        return hr;
    }
    stage=Stage::primary;
    DIAG_LIMIT("Original DirectInput8Create call: begin",8);
    const auto hr=primary();
    DIAG_LIMIT_CODE("Original DirectInput8Create call: returned (HRESULT)",hr,8);
    return hr;
}

struct SystemInput {
    HMODULE module=nullptr; // hold successful load for object/vtable lifetime
    CreateFn original=nullptr;
    ClassFn factory=nullptr;
    void resolve(HMODULE proxy) noexcept;
    Route route() const noexcept {
        return original?Route::primary:factory?Route::alternate:Route::unavailable;
    }
#ifdef METRO_CRASH_DIAGNOSTIC
    void describe_request(DWORD version,REFIID iid,LPUNKNOWN outer) const noexcept;
#endif
    HRESULT alternate(HINSTANCE h,DWORD version,REFIID iid,LPVOID* out,LPUNKNOWN outer) const;
};
}
