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
#include <mutex>
#include <algorithm>
#include <iterator>
#include "tracker.h"
#include "hud.h"
#include "hotkeys.h"
#include "render_surface.h"
using Microsoft::WRL::ComPtr;
using PresentFn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*,UINT,UINT);
using Present1Fn=HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*,UINT,UINT,const DXGI_PRESENT_PARAMETERS*);
// Separate legacy DX11, flip-model DX11 and DX12 probe implementations.
static PresentFn orig[3]{};
static Present1Fn orig1[3]{};
static void* targets[3]{};
static void* targets1[3]{};
static std::mutex uiMutex;
static thread_local bool inside=false;
static render_surface::Selection selection;
static render_surface::Retry retry;
static ComPtr<ID3D11Device> device;
static ComPtr<ID3D11DeviceContext> context;
static HWND backendWindow=nullptr;
static ImGuiContext* gui=nullptr;
static bool win32Ready=false, dx11Ready=false;
static hotkeys::Settings settings;
static bool hints=false, hintDown=false;
static bool visible=true, keyWasDown=false;

static bool usable_window(HWND w) {
    return w && IsWindow(w) && IsWindowVisible(w) && !IsIconic(w);
}
static bool focused_window(HWND w, HWND foreground) {
    return foreground && (w==foreground || IsChild(foreground,w));
}

// No persistent reference to a swap chain or its back buffer. The context
// and ImGui backend are reused for the same device/window, regardless of
// which swap chain is presenting, and rebuilt only when needed.
static void reset_gui() {
    if(gui) {
        ImGui::SetCurrentContext(gui);
        if(dx11Ready) ImGui_ImplDX11_Shutdown();
        if(win32Ready) ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(gui);
    }
    gui=nullptr; dx11Ready=false; win32Ready=false;
    backendWindow=nullptr; context.Reset(); device.Reset();
}

static bool ensure_gui(ID3D11Device* d,HWND w) {
    if(gui && device.Get()==d && backendWindow==w) {
        ImGui::SetCurrentContext(gui);
        return true;
    }
    reset_gui();
    device=d;
    device->GetImmediateContext(&context);
    if(!context) { reset_gui(); return false; }
    IMGUI_CHECKVERSION();
    gui=ImGui::CreateContext();
    if(!gui) { reset_gui(); return false; }
    ImGui::SetCurrentContext(gui);
    ImGui::GetIO().IniFilename=nullptr;
    ImGui::GetIO().LogFilename=nullptr;
    hud_init_fonts(settings.keys,settings.position);
    win32Ready=ImGui_ImplWin32_Init(w);
    if(!win32Ready) { reset_gui(); return false; }
    dx11Ready=ImGui_ImplDX11_Init(device.Get(),context.Get());
    if(!dx11Ready || !ImGui_ImplDX11_CreateDeviceObjects()) {
        reset_gui(); return false;
    }
    backendWindow=w;
    return true;
}

struct Frame {
    std::uint64_t ticket=0;
    bool drawn=false;
};

static Frame draw(IDXGISwapChain* sc,UINT flags,std::uint64_t now) {
    if(flags & DXGI_PRESENT_TEST) return {};
    std::lock_guard<std::mutex> guard(uiMutex);
    DXGI_SWAP_CHAIN_DESC desc{};
    if(FAILED(sc->GetDesc(&desc)) || !usable_window(desc.OutputWindow)) return {};
    DWORD pid=0; GetWindowThreadProcessId(desc.OutputWindow,&pid);
    if(pid!=GetCurrentProcessId()) return {};
    ComPtr<ID3D11Device> d;
    if(FAILED(sc->GetDevice(IID_PPV_ARGS(&d)))) return {};
    ComPtr<IUnknown> identity;
    if(FAILED(sc->QueryInterface(IID_PPV_ARGS(&identity)))) return {};

    // Use real buffer dimensions, not the initial window or the desktop
    // resolution. A video surface, resized window or DPI-scaled window may
    // have a different size from GetClientRect.
    ComPtr<ID3D11Texture2D> back;
    if(FAILED(sc->GetBuffer(0,IID_PPV_ARGS(&back)))) return {};
    D3D11_TEXTURE2D_DESC bd{}; back->GetDesc(&bd);
    if(bd.Width<260 || bd.Height<220) return {};
    const HWND foreground=GetForegroundWindow();
    const bool focused=focused_window(desc.OutputWindow,foreground);
    const render_surface::Candidate candidate{
        {reinterpret_cast<std::uintptr_t>(identity.Get()),
         reinterpret_cast<std::uintptr_t>(desc.OutputWindow),
         reinterpret_cast<std::uintptr_t>(d.Get())},
        static_cast<std::uint64_t>(bd.Width)*bd.Height,focused};
    const HWND previous=reinterpret_cast<HWND>(selection.key().window);
    if(!selection.accepts(candidate,now,usable_window(previous),
                          focused_window(previous,foreground))) return {};
    if(!retry.allowed(candidate.key,now)) return {};

    // Do not permanently lock onto a surface that failed initialization.
    // Retry an isolated failed candidate at a bounded interval; another
    // surface can be tried immediately.
    try {
        if(!ensure_gui(d.Get(),desc.OutputWindow)) {
            retry.failed(candidate.key,now); return {};
        }
        retry.clear();
        // Keep the user's visibility, task view and edge-trigger state
        // across transitions. F10 must also work while the HUD is hidden.
        const bool down=(GetAsyncKeyState(settings.keys.hud)&0x8000)!=0;
        if(hotkeys::pressed(keyWasDown,down,focused))visible=!visible;
        const bool hd=(GetAsyncKeyState(settings.keys.hints)&0x8000)!=0;
        if(hotkeys::pressed(hintDown,hd,focused))hints=!hints;
        if(!visible) return {selection.mark_ready(candidate,now),false};

        ComPtr<ID3D11RenderTargetView> rtv;
        if(FAILED(d->CreateRenderTargetView(back.Get(),nullptr,&rtv))) return {};
        ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame();
        auto& io=ImGui::GetIO();
        io.DisplaySize=ImVec2(static_cast<float>(bd.Width),static_cast<float>(bd.Height));
        io.DisplayFramebufferScale=ImVec2(1.f,1.f);
        ImGui::NewFrame();
        float scroll=0.0f;
        if(focused && (GetAsyncKeyState(VK_CONTROL)&0x8000)){
            if(GetAsyncKeyState(VK_UP)&0x8000)scroll-=360.0f*io.DeltaTime;
            if(GetAsyncKeyState(VK_DOWN)&0x8000)scroll+=360.0f*io.DeltaTime;
        }
        hud_draw(tracker_view(),hints,scroll);
        ImGui::Render();

        // Preserve the game's render targets, including the depth target,
        // even if an exception is thrown during overlay rendering.
        struct RestoreTargets {
            ID3D11DeviceContext* ctx;
            ID3D11RenderTargetView* old[8]{};
            ID3D11DepthStencilView* depth=nullptr;
            explicit RestoreTargets(ID3D11DeviceContext* c):ctx(c) {
                ctx->OMGetRenderTargets(8,old,&depth);
            }
            ~RestoreTargets() {
                ctx->OMSetRenderTargets(8,old,depth);
                for(auto* p:old) if(p) p->Release();
                if(depth) depth->Release();
            }
        } restore(context.Get());
        ID3D11RenderTargetView* view=rtv.Get();
        context->OMSetRenderTargets(1,&view,nullptr);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        return {selection.mark_ready(candidate,now),true};
    } catch(...) {
        // Never allow an overlay C++ exception to escape the Present hook.
        // Destroy any partially initialized backend and try again later.
        reset_gui(); selection.invalidate(); retry.failed(candidate.key,now);
        return {};
    }
}

static void report(Frame frame,HRESULT hr) {
    if(!frame.ticket || hr==S_OK) return;
    std::lock_guard<std::mutex> guard(uiMutex);
    selection.report(frame.ticket,false);
}

struct PresentGuard {
    PresentGuard(){ inside=true; }
    ~PresentGuard(){ inside=false; }
};
template<int I> static HRESULT STDMETHODCALLTYPE hook(IDXGISwapChain* s,UINT a,UINT b) {
    if(inside) return orig[I](s,a,b);
    PresentGuard guard;
    Frame frame{};
    try { frame=draw(s,b,GetTickCount64()); } catch(...) {}
    const auto hr=orig[I](s,a,b);
    report(frame,hr);
    return hr;
}
template<int I> static HRESULT STDMETHODCALLTYPE hook1(IDXGISwapChain1* s,UINT a,UINT b,const DXGI_PRESENT_PARAMETERS* p) {
    if(inside) return orig1[I](s,a,b,p);
    PresentGuard guard;
    Frame frame{};
    try { frame=draw(s,b,GetTickCount64()); } catch(...) {}
    const auto hr=orig1[I](s,a,b,p);
    report(frame,hr);
    return hr;
}
static void install(IDXGISwapChain* s,int i) {
    static const void* hooks[]={reinterpret_cast<void*>(&hook<0>),
        reinterpret_cast<void*>(&hook<1>),reinterpret_cast<void*>(&hook<2>)};
    static const void* hooks1[]={reinterpret_cast<void*>(&hook1<0>),
        reinterpret_cast<void*>(&hook1<1>),reinterpret_cast<void*>(&hook1<2>)};
    auto vt=*reinterpret_cast<void***>(s); void* t=vt[8];
    if(std::find(std::begin(targets),std::end(targets),t)==std::end(targets)) {
        auto status=MH_CreateHook(t,const_cast<void*>(hooks[i]),reinterpret_cast<void**>(&orig[i]));
        if(status==MH_OK) {
            if(MH_EnableHook(t)==MH_OK) targets[i]=t;
            else { MH_RemoveHook(t); orig[i]=nullptr; }
        }
    }
    ComPtr<IDXGISwapChain1> s1;
    if(SUCCEEDED(s->QueryInterface(IID_PPV_ARGS(&s1)))) {
        auto t1=(*reinterpret_cast<void***>(s1.Get()))[22];
        if(std::find(std::begin(targets1),std::end(targets1),t1)==std::end(targets1)) {
            auto status=MH_CreateHook(t1,const_cast<void*>(hooks1[i]),reinterpret_cast<void**>(&orig1[i]));
            if(status==MH_OK) {
                if(MH_EnableHook(t1)==MH_OK) targets1[i]=t1;
                else { MH_RemoveHook(t1); orig1[i]=nullptr; }
            }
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
       SUCCEEDED(f->CreateSwapChainForHwnd(d.Get(),w,&sd1,nullptr,nullptr,&s1))) install(s1.Get(),1);
    s1.Reset(); f.Reset(); adapter.Reset(); dxgiDevice.Reset(); d.Reset();
    if(SUCCEEDED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d12))) && SUCCEEDED(d12->CreateCommandQueue(&qd,IID_PPV_ARGS(&q))) && SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f))) && SUCCEEDED(f->CreateSwapChainForHwnd(q.Get(),w,&sd1,nullptr,nullptr,&s1))) install(s1.Get(),2);
    s1.Reset(); q.Reset(); d12.Reset(); f.Reset(); DestroyWindow(w);
}

#ifdef METRO_RENDERER_TEST
// Compiled only into the isolated Windows test executable, never the DLL.
bool renderer_test_draw(IDXGISwapChain* sc,UINT flags,std::uint64_t now) {
    return draw(sc,flags,now).drawn;
}
void renderer_test_visible(bool value) { visible=value; }
void renderer_test_reset() {
    std::lock_guard<std::mutex> guard(uiMutex);
    reset_gui(); selection.invalidate(); retry.clear();
    visible=true; hints=false; keyWasDown=false; hintDown=false;
}
#endif
