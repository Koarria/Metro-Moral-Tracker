#define WIN32_LEAN_AND_MEAN
#include "renderer_dx12.h"
#include "diagnostics.h"
#include <MinHook.h>
#include <wrl/client.h>
#include <array>
#include <mutex>
#include <atomic>
#include <utility>
#include <dxgi1_6.h>
using Microsoft::WRL::ComPtr;

namespace {
// The slot number captures the exact trampoline, even when a new wrapper
// replaces a vtable or different DXGI implementations present simultaneously.
// No guessed "last queue", no vtable-pointer modification, no unhooking live code.
template<class Fn,std::size_t N=8> struct Hooks {
    std::array<void*,N> targets{};
    std::array<std::atomic<Fn>,N> original{};
    std::mutex lock;
    bool add(void* target,const std::array<Fn,N>& detours,const char* name) noexcept {
        if(!target)return false;
        try{
            std::lock_guard<std::mutex> g(lock);
            for(auto t:targets)if(t==target)return true;
            for(std::size_t i=0;i<N;++i){
                if(targets[i])continue;
                void* trampoline=nullptr;
                auto status=MH_CreateHook(target,reinterpret_cast<void*>(detours[i]),&trampoline);
                if(status!=MH_OK){
                    diagnostic("Hook %s nicht installiert: MinHook %d.",name,int(status));return false;
                }
                original[i].store(reinterpret_cast<Fn>(trampoline),std::memory_order_release);
                status=MH_EnableHook(target);
                if(status==MH_OK){targets[i]=target;diagnostic("Hook %s installiert (Slot %u).",name,unsigned(i));return true;}
                MH_RemoveHook(target);
                original[i].store(nullptr,std::memory_order_release);
                diagnostic("Hook %s konnte nicht aktiviert werden: %d.",name,int(status));return false;
            }
            diagnostic("Hook %s: Kapazitaet erreicht; neuer Einstieg bleibt unveraendert.",name);
        }catch(...){}
        return false;
    }
    template<std::size_t I> Fn get()const noexcept{return original[I].load(std::memory_order_acquire);}
};
#define DETOURS(f) {&f<0>,&f<1>,&f<2>,&f<3>,&f<4>,&f<5>,&f<6>,&f<7>}
template<class T> void* method(T* obj,unsigned index){
    return obj?(*reinterpret_cast<void***>(obj))[index]:nullptr;
}

using FactoryFn=HRESULT(WINAPI*)(REFIID,void**);
using Factory2Fn=HRESULT(WINAPI*)(UINT,REFIID,void**);
using CreateFn=HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory*,IUnknown*,DXGI_SWAP_CHAIN_DESC*,IDXGISwapChain**);
using CreateHwndFn=HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory2*,IUnknown*,HWND,const DXGI_SWAP_CHAIN_DESC1*,const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*,IDXGIOutput*,IDXGISwapChain1**);
using PresentFn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
using Present1Fn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*,UINT,UINT,const DXGI_PRESENT_PARAMETERS*);
using ResizeFn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT,UINT,DXGI_FORMAT,UINT);
using Resize1Fn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*,UINT,UINT,UINT,DXGI_FORMAT,UINT,const UINT*,IUnknown* const*);
using FullscreenFn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,BOOL,IDXGIOutput*);
using ColorFn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain3*,DXGI_COLOR_SPACE_TYPE);
struct Tables {
    Hooks<FactoryFn> factory;
    Hooks<Factory2Fn> factory2;
    Hooks<CreateFn> create;
    Hooks<CreateHwndFn> hwnd;
    Hooks<PresentFn> present;
    Hooks<Present1Fn> present1;
    Hooks<ResizeFn> resize;
    Hooks<Resize1Fn> resize1;
    Hooks<FullscreenFn> fullscreen;
    Hooks<ColorFn> color;
};
Tables& tables(){static Tables* t=new Tables;return *t;}
void hook_chain(IDXGISwapChain* sc) noexcept;
void hook_factory(IUnknown* raw) noexcept;

thread_local bool in_present=false;
struct PresentGuard {
    PresentGuard(){in_present=true;}
    ~PresentGuard(){in_present=false;}
};
struct Transition {
    explicit Transition(IDXGISwapChain* sc){renderer_transition_begin(sc);}
    ~Transition(){renderer_transition_end();}
};

template<std::size_t I> HRESULT STDMETHODCALLTYPE present_hook(IDXGISwapChain* sc,UINT sync,UINT flags){
    auto original=tables().present.get<I>();
    if(in_present)return original(sc,sync,flags);
    PresentGuard guard;
    auto frame=renderer_present(sc,flags);
    const auto hr=original(sc,sync,flags);
    renderer_present_result(frame,hr);
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE present1_hook(IDXGISwapChain1* sc,UINT sync,UINT flags,const DXGI_PRESENT_PARAMETERS* p){
    auto original=tables().present1.get<I>();
    if(in_present)return original(sc,sync,flags,p);
    PresentGuard guard;
    auto frame=renderer_present(sc,flags);
    const auto hr=original(sc,sync,flags,p);
    renderer_present_result(frame,hr);
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE resize_hook(IDXGISwapChain* sc,UINT n,UINT w,UINT h,DXGI_FORMAT f,UINT flags){
    Transition guard(sc);
    auto hr=tables().resize.get<I>()(sc,n,w,h,f,flags);
    if(SUCCEEDED(hr))hook_chain(sc);
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE resize1_hook(IDXGISwapChain3* sc,UINT n,UINT w,UINT h,DXGI_FORMAT f,UINT flags,const UINT* masks,IUnknown* const* queues){
    Transition guard(sc);
    auto hr=tables().resize1.get<I>()(sc,n,w,h,f,flags,masks,queues);
    if(SUCCEEDED(hr)){renderer_resize_queues(sc,n,queues);hook_chain(sc);}
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE fullscreen_hook(IDXGISwapChain* sc,BOOL full,IDXGIOutput* out){
    Transition guard(sc);
    auto hr=tables().fullscreen.get<I>()(sc,full,out);
    if(SUCCEEDED(hr))hook_chain(sc);
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE color_hook(IDXGISwapChain3* sc,DXGI_COLOR_SPACE_TYPE color){
    auto hr=tables().color.get<I>()(sc,color);
    if(SUCCEEDED(hr))renderer_color_space(sc,color);
    return hr;
}
void hook_chain(IDXGISwapChain* sc) noexcept {
    if(!sc)return;
    try{
        auto& t=tables();
        t.present.add(method(sc,8),DETOURS(present_hook),"Present");
        t.fullscreen.add(method(sc,10),DETOURS(fullscreen_hook),"SetFullscreenState");
        t.resize.add(method(sc,13),DETOURS(resize_hook),"ResizeBuffers");
        ComPtr<IDXGISwapChain1> sc1;
        if(SUCCEEDED(sc->QueryInterface(IID_PPV_ARGS(&sc1))))
            t.present1.add(method(sc1.Get(),22),DETOURS(present1_hook),"Present1");
        ComPtr<IDXGISwapChain3> sc3;
        if(SUCCEEDED(sc->QueryInterface(IID_PPV_ARGS(&sc3)))){
            t.color.add(method(sc3.Get(),38),DETOURS(color_hook),"SetColorSpace1");
            t.resize1.add(method(sc3.Get(),39),DETOURS(resize1_hook),"ResizeBuffers1");
        }
    }catch(...){}
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE create_hook(IDXGIFactory* self,IUnknown* dev,DXGI_SWAP_CHAIN_DESC* desc,IDXGISwapChain** result){
    auto hr=tables().create.get<I>()(self,dev,desc,result);
    if(SUCCEEDED(hr)&&result&&*result){renderer_attach_queue(*result,dev);hook_chain(*result);}
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE hwnd_hook(IDXGIFactory2* self,IUnknown* dev,HWND win,const DXGI_SWAP_CHAIN_DESC1* desc,const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* full,IDXGIOutput* out,IDXGISwapChain1** result){
    auto hr=tables().hwnd.get<I>()(self,dev,win,desc,full,out,result);
    if(SUCCEEDED(hr)&&result&&*result){renderer_attach_queue(*result,dev);hook_chain(*result);}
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
    auto hr=tables().factory.get<I>()(iid,result);
    if(SUCCEEDED(hr)&&result&&*result)hook_factory(static_cast<IUnknown*>(*result));
    return hr;
}
template<std::size_t I> HRESULT WINAPI factory2_hook(UINT flags,REFIID iid,void** result){
    auto hr=tables().factory2.get<I>()(flags,iid,result);
    if(SUCCEEDED(hr)&&result&&*result)hook_factory(static_cast<IUnknown*>(*result));
    return hr;
}
#undef DETOURS
}
bool start_dxgi_hooks() noexcept{
    try{
        auto mh=MH_Initialize();
        if(mh!=MH_OK&&mh!=MH_ERROR_ALREADY_INITIALIZED){
            diagnostic("MinHook konnte nicht initialisiert werden: %d.",int(mh));return false;
        }
        // DXGI exports and the live factory methods are intercepted BEFORE
        // forwarding the first DirectInput create when the game calls early.
        // If a factory existed already, the probe's identical method code also
        // covers subsequent swapchain creation on that implementation.
        HMODULE dxgi=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dxgi){diagnostic("System-DXGI nicht geladen.");return false;}
        auto& t=tables();
        bool a=t.factory.add(reinterpret_cast<void*>(GetProcAddress(dxgi,"CreateDXGIFactory")),
                             {&factory_hook<0>,&factory_hook<1>,&factory_hook<2>,&factory_hook<3>,&factory_hook<4>,&factory_hook<5>,&factory_hook<6>,&factory_hook<7>},"CreateDXGIFactory");
        bool b=t.factory.add(reinterpret_cast<void*>(GetProcAddress(dxgi,"CreateDXGIFactory1")),
                             {&factory_hook<0>,&factory_hook<1>,&factory_hook<2>,&factory_hook<3>,&factory_hook<4>,&factory_hook<5>,&factory_hook<6>,&factory_hook<7>},"CreateDXGIFactory1");
        bool c=t.factory2.add(reinterpret_cast<void*>(GetProcAddress(dxgi,"CreateDXGIFactory2")),
                             {&factory2_hook<0>,&factory2_hook<1>,&factory2_hook<2>,&factory2_hook<3>,&factory2_hook<4>,&factory2_hook<5>,&factory2_hook<6>,&factory2_hook<7>},"CreateDXGIFactory2");
        ComPtr<IDXGIFactory2> f;
        auto create=reinterpret_cast<FactoryFn>(GetProcAddress(dxgi,"CreateDXGIFactory1"));
        bool probe=create&&SUCCEEDED(create(IID_PPV_ARGS(&f)));
        if(probe)hook_factory(f.Get());
        diagnostic("DXGI Factory-Hooks bereit: %d / %d / %d, Testfactory=%d.",int(a),int(b),int(c),int(probe));
        return a||b||c||probe;
    }catch(...){return false;}
}
void probe_dx12_hooks() noexcept{
    // Hidden probe is only a way to discover the exact runtime method code;
    // its queue is never used for drawing the game. Early real chain creation
    // already installs its own method targets, even without this probe.
    HWND w=nullptr;
    try{
        ComPtr<IDXGIFactory2> f;
        ComPtr<ID3D12Device> d;
        ComPtr<ID3D12CommandQueue> q;
        ComPtr<IDXGISwapChain1> sc;
        D3D12_COMMAND_QUEUE_DESC qd{};qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
        DXGI_SWAP_CHAIN_DESC1 sd{};sd.Width=64;sd.Height=64;sd.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount=2;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        w=CreateWindowExW(0,L"STATIC",L"Metro Exodus M01 probe",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        bool success=w&&SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))&&
                     SUCCEEDED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)))&&
                     SUCCEEDED(d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)))&&
                     SUCCEEDED(f->CreateSwapChainForHwnd(q.Get(),w,&sd,nullptr,nullptr,&sc));
        if(success)hook_chain(sc.Get());
        diagnostic("DX12 Testswapchain: %s. Echte Swapchain wird separat erkannt.",success?"OK":"nicht verfuegbar");
        sc.Reset();q.Reset();d.Reset();f.Reset();
    }catch(...){}
    if(w)DestroyWindow(w);
}
