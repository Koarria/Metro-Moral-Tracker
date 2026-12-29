#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <mutex>
#include <algorithm>
#include "tracker.h"
#include "hud.h"
#include "hotkeys.h"
#include "render_surface.h"
#include "renderer.h"
using Microsoft::WRL::ComPtr;
static std::mutex uiMutex;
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

void renderer_configure(const hotkeys::Settings& config) {
    std::lock_guard<std::mutex> guard(uiMutex);
    settings=config;
}

RendererFrame renderer_draw(IDXGISwapChain* sc,UINT flags,std::uint64_t now) {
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

void renderer_report(RendererFrame frame,HRESULT hr) {
    if(!frame.ticket || hr==S_OK) return;
    std::lock_guard<std::mutex> guard(uiMutex);
    selection.report(frame.ticket,false);
}

#ifdef METRO_RENDERER_TEST
// Compiled only into the isolated Windows test executable, never the DLL.
bool renderer_test_draw(IDXGISwapChain* sc,UINT flags,std::uint64_t now) {
    return renderer_draw(sc,flags,now).drawn;
}
void renderer_test_visible(bool value) { visible=value; }
void renderer_test_reset() {
    std::lock_guard<std::mutex> guard(uiMutex);
    reset_gui(); selection.invalidate(); retry.clear();
    visible=true; hints=false; keyWasDown=false; hintDown=false;
}
#endif
