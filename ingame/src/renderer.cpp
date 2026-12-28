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
#include "diagnostics.h"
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
        DIAG_EVENT("Backend reset device=%llx window=%llx",diag::id(device.Get()),diag::id(backendWindow));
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
    DIAG_EVENT("Backend initialize device=%llx window=%llx",diag::id(d),diag::id(w));
    reset_gui();
    device=d;
    device->GetImmediateContext(&context);
    if(!context) { DIAG_EVENT("Backend failed: no immediate context"); reset_gui(); return false; }
    IMGUI_CHECKVERSION();
    gui=ImGui::CreateContext();
    if(!gui) { DIAG_EVENT("Backend failed: ImGui CreateContext"); reset_gui(); return false; }
    ImGui::SetCurrentContext(gui);
    ImGui::GetIO().IniFilename=nullptr;
    ImGui::GetIO().LogFilename=nullptr;
    hud_init_fonts(settings.keys,settings.position);
    win32Ready=ImGui_ImplWin32_Init(w);
    if(!win32Ready) { DIAG_EVENT("Backend failed: Win32 Init"); reset_gui(); return false; }
    dx11Ready=ImGui_ImplDX11_Init(device.Get(),context.Get());
    if(!dx11Ready || !ImGui_ImplDX11_CreateDeviceObjects()) {
        DIAG_EVENT("Backend failed: DX11 Init/CreateDeviceObjects dx11Ready=%d",dx11Ready);
        reset_gui(); return false;
    }
    backendWindow=w;
    DIAG_EVENT("Backend ready device=%llx window=%llx",diag::id(d),diag::id(w));
    return true;
}

struct Frame {
    std::uint64_t ticket=0;
    bool drawn=false;
};

static Frame draw(IDXGISwapChain* sc,UINT flags,std::uint64_t now) {
    if(flags & DXGI_PRESENT_TEST) { DIAG_COUNT(Skipped); DIAG_NOTE("SKIP",diag::id(sc),"chain=%llx DXGI_PRESENT_TEST",diag::id(sc)); return {}; }
    std::lock_guard<std::mutex> guard(uiMutex);
    DXGI_SWAP_CHAIN_DESC desc{};
    auto hr=sc->GetDesc(&desc);
    if(FAILED(hr)) {
        DIAG_COUNT(Errors); DIAG_NOTE("ERROR",diag::id(sc),"chain=%llx GetDesc=0x%08lx",diag::id(sc),static_cast<unsigned long>(hr));
        return {};
    }
    if(!usable_window(desc.OutputWindow)) {
        DIAG_COUNT(Skipped);
        DIAG_NOTE("SKIP",diag::id(sc),"chain=%llx window=%llx unusable exists=%d visible=%d iconic=%d",diag::id(sc),diag::id(desc.OutputWindow),IsWindow(desc.OutputWindow),IsWindowVisible(desc.OutputWindow),IsIconic(desc.OutputWindow));
        return {};
    }
    DWORD pid=0; GetWindowThreadProcessId(desc.OutputWindow,&pid);
    if(pid!=GetCurrentProcessId()) { DIAG_COUNT(Skipped); DIAG_NOTE("SKIP",diag::id(sc),"chain=%llx window belongs to another process",diag::id(sc)); return {}; }
    ComPtr<ID3D11Device> d;
    hr=sc->GetDevice(IID_PPV_ARGS(&d));
    if(FAILED(hr)) {
        DIAG_COUNT(Errors);
#ifdef METRO_DIAGNOSTICS
        // Determine the device type when DX11 is unavailable, without rendering on DX12.
        // Querying an unsupported interface is safe; no persistent device reference.
        ComPtr<ID3D12Device> device12;
        auto hr12=sc->GetDevice(IID_PPV_ARGS(&device12));
        DIAG_NOTE("ERROR",diag::id(sc),"chain=%llx GetDevice DX11=0x%08lx DX12=0x%08lx",diag::id(sc),static_cast<unsigned long>(hr),static_cast<unsigned long>(hr12));
#endif
        return {};
    }
    ComPtr<IUnknown> identity;
    hr=sc->QueryInterface(IID_PPV_ARGS(&identity));
    if(FAILED(hr)) { DIAG_COUNT(Errors); DIAG_NOTE("ERROR",diag::id(sc),"chain=%llx IUnknown=0x%08lx",diag::id(sc),static_cast<unsigned long>(hr)); return {}; }

    // Use real buffer dimensions, not the initial window or the desktop
    // resolution. A video surface, resized window or DPI-scaled window may
    // have a different size from GetClientRect.
    ComPtr<ID3D11Texture2D> back;
    hr=sc->GetBuffer(0,IID_PPV_ARGS(&back));
    if(FAILED(hr)) { DIAG_COUNT(Errors); DIAG_NOTE("ERROR",diag::id(sc),"chain=%llx GetBuffer=0x%08lx",diag::id(sc),static_cast<unsigned long>(hr)); return {}; }
    D3D11_TEXTURE2D_DESC bd{}; back->GetDesc(&bd);
    if(bd.Width<260 || bd.Height<220) { DIAG_COUNT(Skipped); DIAG_NOTE("SKIP",diag::id(sc),"chain=%llx too small %ux%u",diag::id(sc),bd.Width,bd.Height); return {}; }
    const HWND foreground=GetForegroundWindow();
    const bool focused=focused_window(desc.OutputWindow,foreground);
    DIAG_NOTE("SURFACE",diag::id(sc),"chain=%llx identity=%llx window=%llx device=%llx buffer=%ux%u format=%d samples=%u windowed=%d swap_effect=%d focused=%d",
        diag::id(sc),diag::id(identity.Get()),diag::id(desc.OutputWindow),diag::id(d.Get()),
        bd.Width,bd.Height,static_cast<int>(bd.Format),bd.SampleDesc.Count,desc.Windowed,static_cast<int>(desc.SwapEffect),focused);
    const render_surface::Candidate candidate{
        {reinterpret_cast<std::uintptr_t>(identity.Get()),
         reinterpret_cast<std::uintptr_t>(desc.OutputWindow),
         reinterpret_cast<std::uintptr_t>(d.Get())},
        static_cast<std::uint64_t>(bd.Width)*bd.Height,focused};
    const HWND previous=reinterpret_cast<HWND>(selection.key().window);
    if(!selection.accepts(candidate,now,usable_window(previous),
                          focused_window(previous,foreground))) {
        DIAG_COUNT(Skipped);
        DIAG_NOTE("SKIP",diag::id(sc),"chain=%llx selection rejected previous_identity=%llx previous_window=%llx",diag::id(sc),diag::id(reinterpret_cast<void*>(selection.key().chain)),diag::id(previous));
        return {};
    }
    if(!retry.allowed(candidate.key,now)) {
        DIAG_COUNT(Skipped); DIAG_NOTE("SKIP",diag::id(sc),"chain=%llx retry cooldown",diag::id(sc)); return {};
    }
    DIAG_NOTE("ACCEPT",diag::id(sc),"chain=%llx accepted",diag::id(sc));

    // Do not permanently lock onto a surface that failed initialization.
    // Retry an isolated failed candidate at a bounded interval; another
    // surface can be tried immediately.
    try {
        if(!ensure_gui(d.Get(),desc.OutputWindow)) {
            DIAG_COUNT(Errors); DIAG_NOTE("ERROR",diag::id(sc),"chain=%llx backend initialization failed",diag::id(sc));
            retry.failed(candidate.key,now); return {};
        }
        retry.clear();
        // Keep the user's visibility, task view and edge-trigger state
        // across transitions. F10 must also work while the HUD is hidden.
        const bool down=(GetAsyncKeyState(settings.keys.hud)&0x8000)!=0;
        if(hotkeys::pressed(keyWasDown,down,focused)){ visible=!visible; DIAG_EVENT("HUD toggle key=%d visible=%d",settings.keys.hud,visible); }
        const bool hd=(GetAsyncKeyState(settings.keys.hints)&0x8000)!=0;
        if(hotkeys::pressed(hintDown,hd,focused)){ hints=!hints; DIAG_EVENT("Hints toggle key=%d hints=%d",settings.keys.hints,hints); }
        if(!visible) { DIAG_COUNT(Hidden); DIAG_NOTE("HIDDEN",diag::id(sc),"chain=%llx HUD hidden by toggle",diag::id(sc)); return {selection.mark_ready(candidate,now),false}; }

        ComPtr<ID3D11RenderTargetView> rtv;
        hr=d->CreateRenderTargetView(back.Get(),nullptr,&rtv);
        if(FAILED(hr)) { DIAG_COUNT(Errors); DIAG_NOTE("ERROR",diag::id(sc),"chain=%llx CreateRenderTargetView=0x%08lx",diag::id(sc),static_cast<unsigned long>(hr)); return {}; }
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
        DIAG_COUNT(Drawn);
        DIAG_NOTE("DRAW",diag::id(sc),"chain=%llx rendered buffer=%ux%u has_vertices=%d",diag::id(sc),bd.Width,bd.Height,ImGui::GetDrawData()->TotalVtxCount>0);
        return {selection.mark_ready(candidate,now),true};
    } catch(...) {
        // Never allow an overlay C++ exception to escape the Present hook.
        // Destroy any partially initialized backend and try again later.
        DIAG_COUNT(Errors); DIAG_NOTE("ERROR",diag::id(sc),"chain=%llx renderer exception; reset and retry",diag::id(sc));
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
    DIAG_COUNT(Present);
    DIAG_NOTE("HOOK",diag::id(s),"Present slot=%d chain=%llx flags=0x%x",I,diag::id(s),b);
    PresentGuard guard;
    Frame frame{};
    try { frame=draw(s,b,GetTickCount64()); } catch(...) { DIAG_COUNT(Errors); DIAG_NOTE("ERROR",diag::id(s),"chain=%llx outer draw exception",diag::id(s)); }
    const auto hr=orig[I](s,a,b);
    DIAG_NOTE("RESULT",diag::id(s),"chain=%llx Present result=0x%08lx drawn=%d",diag::id(s),static_cast<unsigned long>(hr),frame.drawn);
    report(frame,hr);
    return hr;
}
template<int I> static HRESULT STDMETHODCALLTYPE hook1(IDXGISwapChain1* s,UINT a,UINT b,const DXGI_PRESENT_PARAMETERS* p) {
    if(inside) return orig1[I](s,a,b,p);
    DIAG_COUNT(Present1);
    DIAG_NOTE("HOOK1",diag::id(s),"Present1 slot=%d chain=%llx flags=0x%x",I,diag::id(s),b);
    PresentGuard guard;
    Frame frame{};
    try { frame=draw(s,b,GetTickCount64()); } catch(...) { DIAG_COUNT(Errors); DIAG_NOTE("ERROR",diag::id(s),"chain=%llx outer draw exception",diag::id(s)); }
    const auto hr=orig1[I](s,a,b,p);
    DIAG_NOTE("RESULT",diag::id(s),"chain=%llx Present result=0x%08lx drawn=%d",diag::id(s),static_cast<unsigned long>(hr),frame.drawn);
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
        DIAG_EVENT("Probe slot=%d Present target=%llx CreateHook=%d",i,diag::id(t),static_cast<int>(status));
        if(status==MH_OK) {
            auto enabled=MH_EnableHook(t);
            DIAG_EVENT("Probe slot=%d Present EnableHook=%d",i,static_cast<int>(enabled));
            if(enabled==MH_OK) targets[i]=t;
            else { MH_RemoveHook(t); orig[i]=nullptr; }
        }
    } else DIAG_EVENT("Probe slot=%d Present duplicate target=%llx",i,diag::id(t));
    ComPtr<IDXGISwapChain1> s1;
    if(SUCCEEDED(s->QueryInterface(IID_PPV_ARGS(&s1)))) {
        auto t1=(*reinterpret_cast<void***>(s1.Get()))[22];
        if(std::find(std::begin(targets1),std::end(targets1),t1)==std::end(targets1)) {
            auto status=MH_CreateHook(t1,const_cast<void*>(hooks1[i]),reinterpret_cast<void**>(&orig1[i]));
            DIAG_EVENT("Probe slot=%d Present1 target=%llx CreateHook=%d",i,diag::id(t1),static_cast<int>(status));
            if(status==MH_OK) {
                auto enabled=MH_EnableHook(t1);
                DIAG_EVENT("Probe slot=%d Present1 EnableHook=%d",i,static_cast<int>(enabled));
                if(enabled==MH_OK) targets1[i]=t1;
                else { MH_RemoveHook(t1); orig1[i]=nullptr; }
            }
        } else DIAG_EVENT("Probe slot=%d Present1 duplicate target=%llx",i,diag::id(t1));
    } else DIAG_EVENT("Probe slot=%d no IDXGISwapChain1",i);
}
void start_renderer_probe(const hotkeys::Settings& config) {
    settings=config;
    const auto mh=MH_Initialize();
    DIAG_EVENT("MinHook initialize=%d",static_cast<int>(mh));
    if(mh!=MH_OK) return;
    HWND w=CreateWindowExW(0,L"STATIC",L"Metro Moral Tracker probe",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!w) { DIAG_EVENT("Probe CreateWindow failed error=%lu",GetLastError()); return; }
    DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount=2; sd.BufferDesc.Width=64; sd.BufferDesc.Height=64; sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow=w; sd.SampleDesc.Count=1; sd.Windowed=TRUE; sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    ComPtr<IDXGISwapChain> sc; ComPtr<ID3D11Device> d;
    auto hr=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&sd,&sc,&d,nullptr,nullptr);
    DIAG_EVENT("Probe DX11 legacy result=0x%08lx",static_cast<unsigned long>(hr));
    if(SUCCEEDED(hr)) install(sc.Get(),0);
    sc.Reset();
    ComPtr<ID3D12Device> d12; ComPtr<ID3D12CommandQueue> q; ComPtr<IDXGIFactory2> f; ComPtr<IDXGISwapChain1> s1;
    D3D12_COMMAND_QUEUE_DESC qd{}; qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    DXGI_SWAP_CHAIN_DESC1 sd1{}; sd1.Width=64; sd1.Height=64; sd1.Format=DXGI_FORMAT_R8G8B8A8_UNORM; sd1.SampleDesc.Count=1; sd1.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sd1.BufferCount=2; sd1.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    // Probe the DX11 flip path too: its Present entry point need not be
    // identical to the legacy (discard) path used by the intro.
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    if(d && SUCCEEDED(hr=d.As(&dxgiDevice)) &&
       SUCCEEDED(hr=dxgiDevice->GetAdapter(&adapter)) &&
       SUCCEEDED(hr=adapter->GetParent(IID_PPV_ARGS(&f))) &&
       SUCCEEDED(hr=f->CreateSwapChainForHwnd(d.Get(),w,&sd1,nullptr,nullptr,&s1))) install(s1.Get(),1);
    DIAG_EVENT("Probe DX11 flip result=0x%08lx",static_cast<unsigned long>(hr));
    s1.Reset(); f.Reset(); adapter.Reset(); dxgiDevice.Reset(); d.Reset();
    if(SUCCEEDED(hr=D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d12))) && SUCCEEDED(hr=d12->CreateCommandQueue(&qd,IID_PPV_ARGS(&q))) && SUCCEEDED(hr=CreateDXGIFactory1(IID_PPV_ARGS(&f))) && SUCCEEDED(hr=f->CreateSwapChainForHwnd(q.Get(),w,&sd1,nullptr,nullptr,&s1))) install(s1.Get(),2);
    DIAG_EVENT("Probe DX12 result=0x%08lx",static_cast<unsigned long>(hr));
    s1.Reset(); q.Reset(); d12.Reset(); f.Reset(); DestroyWindow(w);
    DIAG_EVENT("Probe finished Present installed=%d%d%d Present1 installed=%d%d%d",targets[0]!=nullptr,targets[1]!=nullptr,targets[2]!=nullptr,targets1[0]!=nullptr,targets1[1]!=nullptr,targets1[2]!=nullptr);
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
