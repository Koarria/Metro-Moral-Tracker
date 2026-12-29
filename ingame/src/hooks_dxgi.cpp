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

using Microsoft::WRL::ComPtr;
namespace {
// Each distinct runtime implementation gets its own correctly typed
// trampoline. A later real swap chain may differ from every probe chain.
template<class Fn,std::size_t N=8> struct Hooks {
    std::array<void*,N> targets{};
    std::array<std::atomic<Fn>,N> original{};
    std::mutex lock;
    bool add(void* target,const std::array<Fn,N>& detours,const char* /*name*/) noexcept {
        if(!target)return false;
        try{
            std::lock_guard<std::mutex> g(lock);
            for(auto t:targets)if(t==target)return true;
            for(std::size_t i=0;i<N;++i){
                if(targets[i])continue;
                void* trampoline=nullptr;
                auto status=MH_CreateHook(target,reinterpret_cast<void*>(detours[i]),&trampoline);
                if(status!=MH_OK)return false;
                original[i].store(reinterpret_cast<Fn>(trampoline),std::memory_order_release);
                status=MH_EnableHook(target);
                if(status==MH_OK){targets[i]=target;return true;}
                MH_RemoveHook(target);
                original[i].store(nullptr,std::memory_order_release);
                return false;
            }
            // No more free slots: leave this implementation unmodified.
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

struct Tables {
    Hooks<FactoryFn> factory;
    Hooks<Factory2Fn> factory2;
    Hooks<CreateFn> create;
    Hooks<CreateHwndFn> hwnd;
    Hooks<PresentFn> present;
    Hooks<Present1Fn> present1;
};
Tables& tables(){static Tables* t=new Tables;return *t;}
void hook_chain(IDXGISwapChain* sc) noexcept;
void hook_factory(IUnknown* raw) noexcept;
thread_local bool in_present=false;
struct PresentGuard {
    PresentGuard(){in_present=true;}
    ~PresentGuard(){in_present=false;}
};

template<std::size_t I> HRESULT STDMETHODCALLTYPE present_hook(IDXGISwapChain* sc,UINT sync,UINT flags){
    auto original=tables().present.get<I>();
    if(in_present)return original(sc,sync,flags);
    PresentGuard guard;
    RendererFrame frame{};
    try{frame=renderer_draw(sc,flags,GetTickCount64());}catch(...){}
    const auto hr=original(sc,sync,flags);
    try{renderer_report(frame,hr);}catch(...){}
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE present1_hook(IDXGISwapChain1* sc,UINT sync,UINT flags,const DXGI_PRESENT_PARAMETERS* p){
    auto original=tables().present1.get<I>();
    if(in_present)return original(sc,sync,flags,p);
    PresentGuard guard;
    RendererFrame frame{};
    try{frame=renderer_draw(sc,flags,GetTickCount64());}catch(...){}
    const auto hr=original(sc,sync,flags,p);
    try{renderer_report(frame,hr);}catch(...){}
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
template<std::size_t I> HRESULT STDMETHODCALLTYPE create_hook(IDXGIFactory* self,IUnknown* dev,DXGI_SWAP_CHAIN_DESC* desc,IDXGISwapChain** result){
    auto hr=tables().create.get<I>()(self,dev,desc,result);
    if(SUCCEEDED(hr)&&result&&*result){hook_chain(*result);}
    return hr;
}
template<std::size_t I> HRESULT STDMETHODCALLTYPE hwnd_hook(IDXGIFactory2* self,IUnknown* dev,HWND win,const DXGI_SWAP_CHAIN_DESC1* desc,const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* full,IDXGIOutput* out,IDXGISwapChain1** result){
    auto hr=tables().hwnd.get<I>()(self,dev,win,desc,full,out,result);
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
            return false;
        }
        // Observe future actual factory creations and seed the factory methods.
        // Existing chains are covered by the three fallback probes below.
        HMODULE dxgi=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dxgi){return false;}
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
        
        return a||b||c||probe;
    }catch(...){return false;}
}
void probe_dxgi_hooks() noexcept {
    // Retain every original FSR/renderer-discovery path. These small hidden
    // swapchains discover methods only; overlay drawing remains DX11-only.
    HWND w=nullptr;
    try {
    w=CreateWindowExW(0,L"STATIC",L"Metro Moral Tracker probe",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!w) return;
    DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount=2; sd.BufferDesc.Width=64; sd.BufferDesc.Height=64; sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow=w; sd.SampleDesc.Count=1; sd.Windowed=TRUE; sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    ComPtr<IDXGISwapChain> sc; ComPtr<ID3D11Device> d;
    auto hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&sd,&sc,&d,nullptr,nullptr);
    if(SUCCEEDED(hr)) hook_chain(sc.Get());
    sc.Reset();
    ComPtr<ID3D12Device> d12; ComPtr<ID3D12CommandQueue> q; ComPtr<IDXGIFactory2> f; ComPtr<IDXGISwapChain1> s1;
    D3D12_COMMAND_QUEUE_DESC qd{}; qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    DXGI_SWAP_CHAIN_DESC1 sd1{}; sd1.Width=64; sd1.Height=64; sd1.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd1.SampleDesc.Count=1; sd1.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd1.BufferCount=2; sd1.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    // Probe the DX11 flip path too: its Present entry point need not be
    // identical to the legacy (discard) path used by the intro.
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    if(d && SUCCEEDED(d.As(&dxgiDevice)) &&
       SUCCEEDED(dxgiDevice->GetAdapter(&adapter)) &&
       SUCCEEDED(adapter->GetParent(IID_PPV_ARGS(&f))) &&
       SUCCEEDED(f->CreateSwapChainForHwnd(d.Get(),w,&sd1,nullptr,nullptr,&s1))) hook_chain(s1.Get());
    s1.Reset(); f.Reset(); adapter.Reset(); dxgiDevice.Reset(); d.Reset();
    if(SUCCEEDED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d12))) && SUCCEEDED(d12->CreateCommandQueue(&qd,IID_PPV_ARGS(&q))) && SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateSwapChainForHwnd(q.Get(),w,&sd1,nullptr,nullptr,&s1))) hook_chain(s1.Get());
    s1.Reset(); q.Reset(); d12.Reset(); f.Reset();
    } catch(...) {}
    if(w)DestroyWindow(w);
}
