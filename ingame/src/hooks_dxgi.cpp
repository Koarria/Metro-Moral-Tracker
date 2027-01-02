#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3d12.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <MinHook.h>
#include <array>
#include <atomic>
#include <mutex>
#include "renderer.h"
#include "diagnostic.h"
#include <cstdio>

using Microsoft::WRL::ComPtr;
namespace {
#ifdef METRO_SAFE_HOOK_STARTUP
std::atomic<bool> drawAllowed{false};
#ifdef METRO_CRASH_DIAGNOSTIC
std::atomic<bool> presentSeen{false}, present1Seen{false}, hudSeen{false}, forwardedSeen{false};
#endif
unsigned queuedHooks=0; // only the startup worker accesses these
bool activationAttempted=false;
bool preparationFailed=false;
#endif
#ifdef METRO_CRASH_DIAGNOSTIC
void hook_event(const char* name,const char* phase) noexcept {
    char message[128]{};
    std::snprintf(message,sizeof(message),"Hook %s: %s",name,phase);
    diagnostic::event(message);
}
void hook_result(const char* name,const char* phase,MH_STATUS status) noexcept {
    char message[128]{};
    std::snprintf(message,sizeof(message),"Hook %s: %s (MinHook status)",name,phase);
    diagnostic::result(message,static_cast<std::uint32_t>(status));
}
template<class Call> HRESULT traced_hr([[maybe_unused]] const char* begin,[[maybe_unused]] const char* end,Call&& call){
    DIAG(begin);
    const auto hr=call();
    DIAG_CODE(end,hr);
    return hr;
}
#else
// Discard checkpoint string arguments at preprocessing time, not merely
// by relying on optimization of an unused function argument.
#define traced_hr(begin,end,call) ((call)())
#endif
// Each distinct runtime implementation gets its own correctly typed
// trampoline. A later real swap chain may differ from every probe chain.
template<class Fn,std::size_t N=8> struct Hooks {
    std::array<void*,N> targets{};
    std::array<std::atomic<Fn>,N> original{};
    std::mutex lock;
#ifdef METRO_CRASH_DIAGNOSTIC
    unsigned diagnosticAttempts=0; // guarded by the same hook-table mutex
#endif
    bool add(void* target,const std::array<Fn,N>& detours,const char* name) noexcept {
#ifndef METRO_CRASH_DIAGNOSTIC
        (void)name;
#endif
        if(!target)return false;
        try{
            std::lock_guard<std::mutex> g(lock);
            for(auto t:targets)if(t==target)return true;
            for(std::size_t i=0;i<N;++i){
                if(targets[i])continue;
                void* trampoline=nullptr;
#ifdef METRO_CRASH_DIAGNOSTIC
                const bool trace=diagnosticAttempts<16;
                if(trace){++diagnosticAttempts;}
#endif
#ifdef METRO_SAFE_HOOK_STARTUP
                // Log target category, never an address. Verify executable committed
                // image memory before asking MinHook to prepare a trampoline.
                MEMORY_BASIC_INFORMATION region{};
                const auto queried=VirtualQuery(target,&region,sizeof(region));
                const auto protection=region.Protect&0xff;
                const bool executable=protection==PAGE_EXECUTE||protection==PAGE_EXECUTE_READ||
                    protection==PAGE_EXECUTE_READWRITE||protection==PAGE_EXECUTE_WRITECOPY;
                if(!queried||region.State!=MEM_COMMIT||region.Type!=MEM_IMAGE||
                   !executable||(region.Protect&PAGE_GUARD)){
#ifdef METRO_CRASH_DIAGNOSTIC
                    hook_event(name,"target is not committed executable image memory; skipped");
#endif
                    return false;
                }
                HMODULE owner=nullptr;
                // Keep a loader reference to the implementation for the lifetime
                // of a prepared hook, even after its probe device is released.
                if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                                       reinterpret_cast<LPCWSTR>(target),&owner)){
#ifdef METRO_CRASH_DIAGNOSTIC
                    hook_event(name,"target module lookup failed; skipped");
#endif
                    return false;
                }
#ifdef METRO_CRASH_DIAGNOSTIC
                const char* ownerLabel=owner&&owner==GetModuleHandleW(L"dxgi.dll")?"target module: DXGI":
                    owner&&owner==GetModuleHandleW(L"d3d11.dll")?"target module: D3D11":
                    owner&&owner==GetModuleHandleW(L"d3d12.dll")?"target module: D3D12":"target module: other image";
                hook_event(name,ownerLabel);
#endif
#endif
#ifdef METRO_CRASH_DIAGNOSTIC
                if(trace)hook_event(name,"MH_CreateHook begin");
#endif
                auto status=MH_CreateHook(target,reinterpret_cast<void*>(detours[i]),&trampoline);
#ifdef METRO_CRASH_DIAGNOSTIC
                if(trace)hook_result(name,"MH_CreateHook returned",status);
#endif
                if(status!=MH_OK){
#ifdef METRO_SAFE_HOOK_STARTUP
                    FreeLibrary(owner);
#endif
                    return false;
                }
                original[i].store(reinterpret_cast<Fn>(trampoline),std::memory_order_release);
#ifdef METRO_SAFE_HOOK_STARTUP
#ifdef METRO_CRASH_DIAGNOSTIC
                if(trace)hook_event(name,"MH_QueueEnableHook begin");
#endif
                status=MH_QueueEnableHook(target);
#ifdef METRO_CRASH_DIAGNOSTIC
                if(trace)hook_result(name,"MH_QueueEnableHook returned",status);
#endif
                if(status==MH_OK){targets[i]=target;++queuedHooks;return true;}
                // Nothing has been activated yet. Do not retry or apply an
                // uncertain queue; fail closed and keep the game running.
                targets[i]=target;
                preparationFailed=true;
#ifdef METRO_CRASH_DIAGNOSTIC
                hook_event(name,"queue failed; activation will be skipped");
#endif
                return false;
#else
#ifdef METRO_CRASH_DIAGNOSTIC
                if(trace)hook_event(name,"MH_EnableHook begin");
#endif
                status=MH_EnableHook(target);
#ifdef METRO_CRASH_DIAGNOSTIC
                if(trace)hook_result(name,"MH_EnableHook returned",status);
#endif
                if(status==MH_OK){targets[i]=target;return true;}
#ifdef METRO_CRASH_DIAGNOSTIC
                if(trace)hook_event(name,"failed activation cleanup begin");
#endif
                MH_RemoveHook(target);
#ifdef METRO_CRASH_DIAGNOSTIC
                if(trace)hook_event(name,"failed activation cleanup returned");
#endif
                original[i].store(nullptr,std::memory_order_release);
                return false;
#endif
            }
            // No more free slots: leave this implementation unmodified.
        }catch(...){}
        return false;
    }
    template<std::size_t I> Fn get()const noexcept{return original[I].load(std::memory_order_acquire);}
};
#define DETOURS(f) {&f<0>,&f<1>,&f<2>,&f<3>,&f<4>,&f<5>,&f<6>,&f<7>}
template<class T> void* method(T* obj,unsigned index){
    if(!obj)return nullptr;
    void** slot=*reinterpret_cast<void***>(obj)+index;
#ifdef METRO_VTABLE_HOOK
    vtable_note_slot(slot);
#endif
    return *slot;
}

#ifndef METRO_SAFE_HOOK_STARTUP
using FactoryFn=HRESULT(WINAPI*)(REFIID,void**);
using Factory2Fn=HRESULT(WINAPI*)(UINT,REFIID,void**);
using CreateFn=HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory*,IUnknown*,DXGI_SWAP_CHAIN_DESC*,IDXGISwapChain**);
using CreateHwndFn=HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory2*,IUnknown*,HWND,const DXGI_SWAP_CHAIN_DESC1*,const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*,IDXGIOutput*,IDXGISwapChain1**);
#endif
using PresentFn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
using Present1Fn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*,UINT,UINT,const DXGI_PRESENT_PARAMETERS*);

struct Tables {
#ifndef METRO_SAFE_HOOK_STARTUP
    Hooks<FactoryFn> factory;
    Hooks<Factory2Fn> factory2;
    Hooks<CreateFn> create;
    Hooks<CreateHwndFn> hwnd;
#endif
    Hooks<PresentFn> present;
    Hooks<Present1Fn> present1;
};
Tables& tables(){static Tables* t=new Tables;return *t;}
void hook_chain(IDXGISwapChain* sc) noexcept;
#ifndef METRO_SAFE_HOOK_STARTUP
void hook_factory(IUnknown* raw) noexcept;
#endif
thread_local bool in_present=false;
struct PresentGuard {
    PresentGuard(){in_present=true;}
    ~PresentGuard(){in_present=false;}
};

template<std::size_t I> HRESULT STDMETHODCALLTYPE present_hook(IDXGISwapChain* sc,UINT sync,UINT flags){
    auto original=tables().present.get<I>();
#ifdef METRO_SAFE_HOOK_STARTUP
    if(!drawAllowed.load(std::memory_order_acquire))return original(sc,sync,flags);
#endif
    if(in_present)return original(sc,sync,flags);
    PresentGuard guard;
#if defined(METRO_SAFE_HOOK_STARTUP) && defined(METRO_CRASH_DIAGNOSTIC)
    presentSeen.store(true,std::memory_order_relaxed);
#endif
    DIAG_FIRST("Present hook entered (first non-recursive call)");
    RendererFrame frame{};
    DIAG_FIRST("Present: renderer_draw begin");
    try{frame=renderer_draw(sc,flags,GetTickCount64());}catch(...){DIAG_FIRST("Present: renderer_draw C++ exception");}
    DIAG_FIRST("Present: renderer_draw returned");
    if(frame.drawn){DIAG_FIRST("Present: first HUD draw completed; original Present about to run");}
    DIAG_FIRST("Present: original call begin");
    const auto hr=original(sc,sync,flags);
#if defined(METRO_SAFE_HOOK_STARTUP) && defined(METRO_CRASH_DIAGNOSTIC)
    if(frame.drawn)hudSeen.store(true,std::memory_order_relaxed);
    if(SUCCEEDED(hr))forwardedSeen.store(true,std::memory_order_relaxed);
#endif
    DIAG_FIRST_CODE("Present: original call returned (HRESULT)",hr);
    if(frame.drawn){DIAG_FIRST_CODE("Present: original call returned after first HUD draw (HRESULT)",hr);}
    try{renderer_report(frame,hr);}catch(...){DIAG_FIRST("Present: renderer_report C++ exception");}
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE present1_hook(IDXGISwapChain1* sc,UINT sync,UINT flags,const DXGI_PRESENT_PARAMETERS* p){
    auto original=tables().present1.get<I>();
#ifdef METRO_SAFE_HOOK_STARTUP
    if(!drawAllowed.load(std::memory_order_acquire))return original(sc,sync,flags,p);
#endif
    if(in_present)return original(sc,sync,flags,p);
    PresentGuard guard;
#if defined(METRO_SAFE_HOOK_STARTUP) && defined(METRO_CRASH_DIAGNOSTIC)
    present1Seen.store(true,std::memory_order_relaxed);
#endif
    DIAG_FIRST("Present1 hook entered (first non-recursive call)");
    RendererFrame frame{};
    DIAG_FIRST("Present1: renderer_draw begin");
    try{frame=renderer_draw(sc,flags,GetTickCount64());}catch(...){DIAG_FIRST("Present1: renderer_draw C++ exception");}
    DIAG_FIRST("Present1: renderer_draw returned");
    if(frame.drawn){DIAG_FIRST("Present1: first HUD draw completed; original Present1 about to run");}
    DIAG_FIRST("Present1: original call begin");
    const auto hr=original(sc,sync,flags,p);
#if defined(METRO_SAFE_HOOK_STARTUP) && defined(METRO_CRASH_DIAGNOSTIC)
    if(frame.drawn)hudSeen.store(true,std::memory_order_relaxed);
    if(SUCCEEDED(hr))forwardedSeen.store(true,std::memory_order_relaxed);
#endif
    DIAG_FIRST_CODE("Present1: original call returned (HRESULT)",hr);
    if(frame.drawn){DIAG_FIRST_CODE("Present1: original call returned after first HUD draw (HRESULT)",hr);}
    try{renderer_report(frame,hr);}catch(...){DIAG_FIRST("Present1: renderer_report C++ exception");}
    return hr;
}
void hook_chain(IDXGISwapChain* sc) noexcept {
    if(!sc)return;
    try{
        auto& t=tables();
        t.present.add(method(sc,8),DETOURS(present_hook),"Present");
        ComPtr<IDXGISwapChain1> sc1;
        if(SUCCEEDED(sc->QueryInterface(IID_PPV_ARGS(&sc1))))
            t.present1.add(method(sc1.Get(),22),DETOURS(present1_hook),"Present1");
    }catch(...){}
}
#ifndef METRO_SAFE_HOOK_STARTUP
template<std::size_t I> HRESULT STDMETHODCALLTYPE create_hook(IDXGIFactory* self,IUnknown* dev,DXGI_SWAP_CHAIN_DESC* desc,IDXGISwapChain** result){
    DIAG_FIRST("CreateSwapChain hook: original call begin");
    auto hr=tables().create.get<I>()(self,dev,desc,result);
    DIAG_FIRST_CODE("CreateSwapChain hook: original returned (HRESULT)",hr);
    if(SUCCEEDED(hr)&&result&&*result){hook_chain(*result);}
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE hwnd_hook(IDXGIFactory2* self,IUnknown* dev,HWND win,const DXGI_SWAP_CHAIN_DESC1* desc,const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* full,IDXGIOutput* out,IDXGISwapChain1** result){
    DIAG_FIRST("CreateSwapChainForHwnd hook: original call begin");
    auto hr=tables().hwnd.get<I>()(self,dev,win,desc,full,out,result);
    DIAG_FIRST_CODE("CreateSwapChainForHwnd hook: original returned (HRESULT)",hr);
    if(SUCCEEDED(hr)&&result&&*result){hook_chain(*result);}
    return hr;
}
void hook_factory(IUnknown* raw) noexcept{
    if(!raw)return;
    try{
        auto& t=tables();
        ComPtr<IDXGIFactory> f;
        if(SUCCEEDED(raw->QueryInterface(IID_PPV_ARGS(&f))))
            t.create.add(method(f.Get(),10),DETOURS(create_hook),"CreateSwapChain");
        ComPtr<IDXGIFactory2> f2;
        if(SUCCEEDED(raw->QueryInterface(IID_PPV_ARGS(&f2))))
            t.hwnd.add(method(f2.Get(),15),DETOURS(hwnd_hook),"CreateSwapChainForHwnd");
    }catch(...){}
}
template<std::size_t I> HRESULT WINAPI factory_hook(REFIID iid,void** result){
    DIAG_FIRST("CreateDXGIFactory hook: original call begin");
    auto hr=tables().factory.get<I>()(iid,result);
    DIAG_FIRST_CODE("CreateDXGIFactory hook: original returned (HRESULT)",hr);
    if(SUCCEEDED(hr)&&result&&*result)hook_factory(static_cast<IUnknown*>(*result));
    return hr;
}
template<std::size_t I> HRESULT WINAPI factory2_hook(UINT flags,REFIID iid,void** result){
    DIAG_FIRST("CreateDXGIFactory2 hook: original call begin");
    auto hr=tables().factory2.get<I>()(flags,iid,result);
    DIAG_FIRST_CODE("CreateDXGIFactory2 hook: original returned (HRESULT)",hr);
    if(SUCCEEDED(hr)&&result&&*result)hook_factory(static_cast<IUnknown*>(*result));
    return hr;
}
#endif
#undef DETOURS
}
bool start_dxgi_hooks() noexcept{
    try{
        DIAG("MinHook initialize: begin");
        auto mh=MH_Initialize();
        DIAG_CODE("MinHook initialize: returned (MinHook status)",mh);
        if(mh!=MH_OK&&mh!=MH_ERROR_ALREADY_INITIALIZED){
            return false;
        }
#ifdef METRO_SAFE_HOOK_STARTUP
        DIAG("Safe DXGI startup: global factory and swap-chain-creation hooks disabled; Present methods only");
        return true;
#else
        // Observe future actual factory creations and seed the factory methods.
        // Existing chains are covered by the three fallback probes below.
        DIAG("System DXGI load: begin");
        HMODULE dxgi=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dxgi){DIAG_CODE("System DXGI load: failed",GetLastError());return false;}
        DIAG("System DXGI load: returned");
        auto& t=tables();
        bool a=t.factory.add(reinterpret_cast<void*>(GetProcAddress(dxgi,"CreateDXGIFactory")),
                             {&factory_hook<0>,&factory_hook<1>,&factory_hook<2>,&factory_hook<3>,&factory_hook<4>,&factory_hook<5>,&factory_hook<6>,&factory_hook<7>},"CreateDXGIFactory");
        bool b=t.factory.add(reinterpret_cast<void*>(GetProcAddress(dxgi,"CreateDXGIFactory1")),
                             {&factory_hook<0>,&factory_hook<1>,&factory_hook<2>,&factory_hook<3>,&factory_hook<4>,&factory_hook<5>,&factory_hook<6>,&factory_hook<7>},"CreateDXGIFactory1");
        bool c=t.factory2.add(reinterpret_cast<void*>(GetProcAddress(dxgi,"CreateDXGIFactory2")),
                             {&factory2_hook<0>,&factory2_hook<1>,&factory2_hook<2>,&factory2_hook<3>,&factory2_hook<4>,&factory2_hook<5>,&factory2_hook<6>,&factory2_hook<7>},"CreateDXGIFactory2");
        ComPtr<IDXGIFactory2> f;
        auto create=reinterpret_cast<FactoryFn>(GetProcAddress(dxgi,"CreateDXGIFactory1"));
        DIAG("DXGI initial factory probe: begin");
        bool probe=create&&SUCCEEDED(traced_hr("DXGI factory CreateDXGIFactory1: begin","DXGI factory CreateDXGIFactory1: returned (HRESULT)",[&]{return create(IID_PPV_ARGS(&f));}));
        if(probe){DIAG("DXGI initial factory method hooks: begin");hook_factory(f.Get());DIAG("DXGI initial factory method hooks: returned");}
        DIAG(probe?"DXGI initial factory probe: successful":"DXGI initial factory probe: unavailable");
        
        return a||b||c||probe;
#endif
    }catch(...){DIAG("DXGI initialization: C++ exception caught");return false;}
}
#ifdef METRO_SAFE_HOOK_STARTUP
#ifdef METRO_CRASH_DIAGNOSTIC
void report_dxgi_status() noexcept{
    DIAG("Safe DXGI status snapshot:");
    DIAG(presentSeen.load(std::memory_order_relaxed)?"  Present observed: YES":"  Present observed: NO");
    DIAG(present1Seen.load(std::memory_order_relaxed)?"  Present1 observed: YES":"  Present1 observed: NO");
    DIAG(hudSeen.load(std::memory_order_relaxed)?"  HUD draw and original call completed: YES":"  HUD draw and original call completed: NO");
    DIAG(forwardedSeen.load(std::memory_order_relaxed)?"  Successful original presentation: YES":"  Successful original presentation: NO");
}
#endif
bool activate_dxgi_hooks() noexcept{
    if(activationAttempted)return drawAllowed.load(std::memory_order_acquire);
    activationAttempted=true;
    DIAG_CODE("Safe DXGI activation: queued method count",queuedHooks);
    if(preparationFailed||!queuedHooks){
        DIAG("Safe DXGI activation: preparation incomplete or no methods; skipped");
        return false;
    }
    // A single MinHook activation pass, only after ALL probe objects are gone.
    // On partial failure retain trampolines, do not retry/unhook live entries,
    // and let any activated detours forward without drawing.
    DIAG("Safe DXGI activation: MH_ApplyQueued begin");
    const auto status=MH_ApplyQueued();
    DIAG_CODE("Safe DXGI activation: MH_ApplyQueued returned (MinHook status)",status);
    if(status!=MH_OK){DIAG("Safe DXGI activation: failed; any enabled detours forward only");return false;}
    drawAllowed.store(true,std::memory_order_release);
    DIAG("Safe DXGI activation: completed; HUD drawing enabled");
    return true;
}
#endif
void probe_dxgi_hooks() noexcept {
    // Retain every original FSR/renderer-discovery path. These small hidden
    // swapchains discover methods only; overlay drawing remains DX11-only.
    HWND w=nullptr;
    try {
    DIAG("Fallback probe window creation: begin");
    w=CreateWindowExW(0,L"STATIC",L"Metro Moral Tracker probe",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!w){DIAG_CODE("Fallback probe window creation: failed",GetLastError());return;}
    DIAG("Fallback probe window creation: returned");
    DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount=2; sd.BufferDesc.Width=64; sd.BufferDesc.Height=64; sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow=w; sd.SampleDesc.Count=1; sd.Windowed=TRUE; sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    ComPtr<IDXGISwapChain> sc; ComPtr<ID3D11Device> d;
    DIAG("DX11 legacy probe: D3D11CreateDeviceAndSwapChain begin");
#if defined(METRO_SAFE_HOOK_STARTUP) && defined(METRO_RENDERER_TEST)
    constexpr auto driver=D3D_DRIVER_TYPE_WARP;
#else
    constexpr auto driver=D3D_DRIVER_TYPE_HARDWARE;
#endif
    auto hr=D3D11CreateDeviceAndSwapChain(nullptr,driver,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&sd,&sc,&d,nullptr,nullptr);
    DIAG_CODE("DX11 legacy probe: D3D11CreateDeviceAndSwapChain returned (HRESULT)",hr);
    if(SUCCEEDED(hr)){DIAG("DX11 legacy probe: chain hooks begin");hook_chain(sc.Get());DIAG("DX11 legacy probe: chain hooks returned");}
    DIAG("DX11 legacy probe: release swap chain begin");
    sc.Reset();
    DIAG("DX11 legacy probe: release swap chain returned");
    ComPtr<ID3D12Device> d12; ComPtr<ID3D12CommandQueue> q; ComPtr<IDXGIFactory2> f; ComPtr<IDXGISwapChain1> s1;
    D3D12_COMMAND_QUEUE_DESC qd{}; qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    DXGI_SWAP_CHAIN_DESC1 sd1{}; sd1.Width=64; sd1.Height=64; sd1.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd1.SampleDesc.Count=1; sd1.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd1.BufferCount=2; sd1.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    // Probe the DX11 flip path too: its Present entry point need not be
    // identical to the legacy (discard) path used by the intro.
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    DIAG("DX11 flip probe: begin");
    if(d && SUCCEEDED(traced_hr("DX11 flip: query DXGI device begin","DX11 flip: query DXGI device returned (HRESULT)",[&]{return d.As(&dxgiDevice);})) &&
       SUCCEEDED(traced_hr("DX11 flip: GetAdapter begin","DX11 flip: GetAdapter returned (HRESULT)",[&]{return dxgiDevice->GetAdapter(&adapter);})) &&
       SUCCEEDED(traced_hr("DX11 flip: GetParent begin","DX11 flip: GetParent returned (HRESULT)",[&]{return adapter->GetParent(IID_PPV_ARGS(&f));})) &&
       SUCCEEDED(traced_hr("DX11 flip: CreateSwapChainForHwnd begin","DX11 flip: CreateSwapChainForHwnd returned (HRESULT)",[&]{return f->CreateSwapChainForHwnd(d.Get(),w,&sd1,nullptr,nullptr,&s1);}))){
        DIAG("DX11 flip: chain hooks begin");hook_chain(s1.Get());DIAG("DX11 flip: chain hooks returned");
    }
    DIAG("DX11 flip probe: release objects begin");
    s1.Reset(); f.Reset(); adapter.Reset(); dxgiDevice.Reset(); d.Reset();
    DIAG("DX11 flip probe: release objects returned");
#ifndef METRO_NO_DX12_PROBE
    DIAG("DX12 probe: begin");
    if(SUCCEEDED(traced_hr("DX12 probe: D3D12CreateDevice begin","DX12 probe: D3D12CreateDevice returned (HRESULT)",[&]{return D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d12));})) &&
       SUCCEEDED(traced_hr("DX12 probe: CreateCommandQueue begin","DX12 probe: CreateCommandQueue returned (HRESULT)",[&]{return d12->CreateCommandQueue(&qd,IID_PPV_ARGS(&q));})) &&
       SUCCEEDED(traced_hr("DX12 probe: CreateDXGIFactory1 begin","DX12 probe: CreateDXGIFactory1 returned (HRESULT)",[&]{return CreateDXGIFactory1(IID_PPV_ARGS(&f));})) &&
       SUCCEEDED(traced_hr("DX12 probe: CreateSwapChainForHwnd begin","DX12 probe: CreateSwapChainForHwnd returned (HRESULT)",[&]{return f->CreateSwapChainForHwnd(q.Get(),w,&sd1,nullptr,nullptr,&s1);}))){
        DIAG("DX12 probe: chain hooks begin");hook_chain(s1.Get());DIAG("DX12 probe: chain hooks returned");
    }
#endif
    DIAG("DX12 probe: release objects begin");
    s1.Reset(); q.Reset(); d12.Reset(); f.Reset();
    DIAG("DX12 probe: release objects returned");
    } catch(...) {DIAG("Fallback probe: C++ exception caught");}
    if(w){DIAG("Fallback probe window destruction: begin");DestroyWindow(w);DIAG("Fallback probe window destruction: returned");}
}
