#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3d12.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <MinHook.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <vector>
#include "tracker.h"
#include "hud.h"
#include "hotkeys.h"
using Microsoft::WRL::ComPtr;
using PresentFn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
using Present1Fn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*,UINT,UINT,const DXGI_PRESENT_PARAMETERS*);
static PresentFn orig[2]{};
static Present1Fn orig1[2]{};
static void* targets[2]{};
static void* targets1[2]{};
static std::mutex uiMutex;
static thread_local bool inside=false;
static IDXGISwapChain* selected=nullptr;
static ComPtr<ID3D11Device> device;
static ComPtr<ID3D11DeviceContext> context;
static ImGuiContext* gui=nullptr;
static hotkeys::Settings settings;
static bool hints=false, hintDown=false;
static bool visible=true, keyWasDown=false, failed=false;
static void draw(IDXGISwapChain* sc, UINT flags) {
    if(flags & DXGI_PRESENT_TEST) return;
    std::lock_guard<std::mutex> guard(uiMutex);
    DXGI_SWAP_CHAIN_DESC desc{};
    if(FAILED(sc->GetDesc(&desc)) || !desc.OutputWindow || !IsWindowVisible(desc.OutputWindow)) return;
    DWORD pid=0; GetWindowThreadProcessId(desc.OutputWindow,&pid);
    if(pid!=GetCurrentProcessId()) return;
    ComPtr<ID3D11Device> d;
    if(FAILED(sc->GetDevice(IID_PPV_ARGS(&d)))) return;
    if(failed || (selected && selected!=sc)) return;
    if(!gui) {
        selected=sc; device=d; device->GetImmediateContext(&context);
        IMGUI_CHECKVERSION(); gui=ImGui::CreateContext();
        ImGui::SetCurrentContext(gui); ImGui::GetIO().IniFilename=nullptr;
        hud_init_fonts(settings.keys,settings.position);
        if(!ImGui_ImplWin32_Init(desc.OutputWindow)) { failed=true; return; }
        if(!ImGui_ImplDX11_Init(device.Get(),context.Get())) { failed=true; return; }
    }
    const bool focused=GetForegroundWindow()==desc.OutputWindow;
    const bool down=(GetAsyncKeyState(settings.keys.hud)&0x8000)!=0;
    if(hotkeys::pressed(keyWasDown,down,focused))visible=!visible;
    const bool hd=(GetAsyncKeyState(settings.keys.hints)&0x8000)!=0;
    if(hotkeys::pressed(hintDown,hd,focused))hints=!hints;
    if(!visible) return;
    // No persistent back-buffer reference: allow ResizeBuffers between frames.
    ComPtr<ID3D11Texture2D> back;
    ComPtr<ID3D11RenderTargetView> rtv;
    if(FAILED(sc->GetBuffer(0,IID_PPV_ARGS(&back))) || FAILED(device->CreateRenderTargetView(back.Get(),nullptr,&rtv))) return;
    ImGui::SetCurrentContext(gui);
    ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
    const bool foreground=GetForegroundWindow()==desc.OutputWindow;
    float scroll=0.0f;
    if(foreground && (GetAsyncKeyState(VK_CONTROL)&0x8000)){
        if(GetAsyncKeyState(VK_UP)&0x8000)scroll-=360.0f*ImGui::GetIO().DeltaTime;
        if(GetAsyncKeyState(VK_DOWN)&0x8000)scroll+=360.0f*ImGui::GetIO().DeltaTime;
    }
    hud_draw(tracker_view(),hints,scroll);
    ImGui::Render();
    ID3D11RenderTargetView* old[8]{}; ID3D11DepthStencilView* depth=nullptr;
    context->OMGetRenderTargets(8,old,&depth);
    ID3D11RenderTargetView* view=rtv.Get(); context->OMSetRenderTargets(1,&view,nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    context->OMSetRenderTargets(8,old,depth);
    for(auto* p:old) if(p) p->Release(); if(depth) depth->Release();
}
template<int I> static HRESULT STDMETHODCALLTYPE hook(IDXGISwapChain* s,UINT a,UINT b) {
    if(inside) return orig[I](s,a,b);
    inside=true; draw(s,b); auto hr=orig[I](s,a,b); inside=false; return hr;
}
template<int I> static HRESULT STDMETHODCALLTYPE hook1(IDXGISwapChain1* s,UINT a,UINT b,const DXGI_PRESENT_PARAMETERS* p) {
    if(inside) return orig1[I](s,a,b,p);
    inside=true; draw(s,b); auto hr=orig1[I](s,a,b,p); inside=false; return hr;
}
static void install(IDXGISwapChain* s,int i) {
    auto vt=*reinterpret_cast<void***>(s); void* t=vt[8];
    if(i==0 || t!=targets[0]) {
        targets[i]=t;
        auto status=MH_CreateHook(t,i==0?reinterpret_cast<void*>(&hook<0>):reinterpret_cast<void*>(&hook<1>),reinterpret_cast<void**>(&orig[i]));
        if(status==MH_OK) MH_EnableHook(t);
    }
    ComPtr<IDXGISwapChain1> s1;
    if(SUCCEEDED(s->QueryInterface(IID_PPV_ARGS(&s1)))) {
        auto t1=(*reinterpret_cast<void***>(s1.Get()))[22];
        if(i==0 || t1!=targets1[0]) {
            targets1[i]=t1;
            auto status=MH_CreateHook(t1,i==0?reinterpret_cast<void*>(&hook1<0>):reinterpret_cast<void*>(&hook1<1>),reinterpret_cast<void**>(&orig1[i]));
            if(status==MH_OK) MH_EnableHook(t1);
        }
    }
}
void start_renderer_probe(const hotkeys::Settings& config) {
    settings=config;
    if(MH_Initialize()!=MH_OK) return;
    HWND w=CreateWindowExW(0,L"STATIC",L"Metro Moral Tracker probe",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!w) return;
    DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount=2; sd.BufferDesc.Width=64; sd.BufferDesc.Height=64; sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow=w; sd.SampleDesc.Count=1; sd.Windowed=TRUE; sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    ComPtr<IDXGISwapChain> sc; ComPtr<ID3D11Device> d;
    auto hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&sd,&sc,&d,nullptr,nullptr);
    if(SUCCEEDED(hr)) install(sc.Get(),0);
    sc.Reset(); d.Reset();
    ComPtr<ID3D12Device> d12; ComPtr<ID3D12CommandQueue> q; ComPtr<IDXGIFactory2> f; ComPtr<IDXGISwapChain1> s1;
    D3D12_COMMAND_QUEUE_DESC qd{}; qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    DXGI_SWAP_CHAIN_DESC1 sd1{}; sd1.Width=64; sd1.Height=64; sd1.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd1.SampleDesc.Count=1; sd1.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd1.BufferCount=2; sd1.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    if(SUCCEEDED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d12))) && SUCCEEDED(d12->CreateCommandQueue(&qd,IID_PPV_ARGS(&q))) && SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateSwapChainForHwnd(q.Get(),w,&sd1,nullptr,nullptr,&s1))) install(s1.Get(),1);
    s1.Reset(); q.Reset(); d12.Reset(); f.Reset(); DestroyWindow(w);
}
