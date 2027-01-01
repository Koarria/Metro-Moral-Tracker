#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include "renderer.h"
#include <wrl/client.h>
#include <imgui.h>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include "hud.h"
#include "render_surface.h"

using Microsoft::WRL::ComPtr;
bool renderer_test_draw(IDXGISwapChain* sc,UINT flags,std::uint64_t now);
void renderer_test_visible(bool value);
void renderer_test_reset();

static bool failFonts=false;
static unsigned initCount=0, drawCount=0, expectedW=0, expectedH=0;
TrackerView tracker_view() { return {}; }
void hud_init_fonts(const hotkeys::Keys&,hotkeys::HudPosition) {
    ++initCount;
    if(failFonts) { failFonts=false; throw std::runtime_error("simulated transient init failure"); }
    ImGui::GetIO().Fonts->AddFontDefault();
}
void hud_draw(const TrackerView&,bool,float) {
    ++drawCount;
    assert(ImGui::GetIO().DisplaySize.x==static_cast<float>(expectedW));
    assert(ImGui::GetIO().DisplaySize.y==static_cast<float>(expectedH));
    ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0,0),ImVec2(32,32),IM_COL32(255,0,0,255));
}

static void check(HRESULT hr,const char* operation) {
    if(FAILED(hr)) {
        std::cerr<<operation<<" failed HRESULT 0x"<<std::hex<<static_cast<unsigned long>(hr)<<"\n";
        throw std::runtime_error(operation);
    }
}
struct Window {
    HWND h;
    Window():h(CreateWindowExW(0,L"STATIC",L"Metro renderer test",
        WS_OVERLAPPEDWINDOW,0,0,800,600,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr)) {
        if(!h) throw std::runtime_error("CreateWindowExW");
        ShowWindow(h,SW_SHOWNOACTIVATE);
        assert(IsWindowVisible(h));
    }
    ~Window() { DestroyWindow(h); }
};
struct Device {
    ComPtr<ID3D11Device> d;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGIFactory> factory;
    ComPtr<ID3D11RenderTargetView> sentinel;
    Device() {
        check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,
              D3D11_SDK_VERSION,&d,nullptr,&ctx),"D3D11CreateDevice WARP");
        ComPtr<IDXGIDevice> dxgi; ComPtr<IDXGIAdapter> adapter;
        check(d.As(&dxgi),"Query IDXGIDevice");
        check(dxgi->GetAdapter(&adapter),"GetAdapter");
        check(adapter->GetParent(IID_PPV_ARGS(&factory)),"GetFactory");
        // Verify that the real overlay leaves the original OM target bound.
        D3D11_TEXTURE2D_DESC td{};td.Width=64;td.Height=64;td.MipLevels=1;td.ArraySize=1;
        td.Format=DXGI_FORMAT_R8G8B8A8_UNORM;td.SampleDesc.Count=1;
        td.Usage=D3D11_USAGE_DEFAULT;td.BindFlags=D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> tex;
        check(d->CreateTexture2D(&td,nullptr,&tex),"Create sentinel");
        check(d->CreateRenderTargetView(tex.Get(),nullptr,&sentinel),"Create sentinel RTV");
        auto* p=sentinel.Get();ctx->OMSetRenderTargets(1,&p,nullptr);
    }
    ComPtr<IDXGISwapChain> chain(HWND hwnd,unsigned w,unsigned h) {
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferDesc.Width=w;sd.BufferDesc.Height=h;sd.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount=1;sd.OutputWindow=hwnd;sd.Windowed=TRUE;sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
        ComPtr<IDXGISwapChain> sc;
        check(factory->CreateSwapChain(d.Get(),&sd,&sc),"CreateSwapChain WARP");
        return sc;
    }
    ComPtr<IDXGISwapChain1> flip_chain(HWND hwnd,unsigned w,unsigned h) {
        ComPtr<IDXGIFactory2> f;
        check(factory.As(&f),"Query IDXGIFactory2");
        DXGI_SWAP_CHAIN_DESC1 sd{};
        sd.Width=w;sd.Height=h;sd.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount=2;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> sc;
        check(f->CreateSwapChainForHwnd(d.Get(),hwnd,&sd,nullptr,nullptr,&sc),"Create flip chain WARP");
        return sc;
    }
    void verify_frame(IDXGISwapChain* sc,std::uint64_t tick,bool shouldDraw,UINT flags=0) {
        ComPtr<ID3D11Texture2D> back;ComPtr<ID3D11RenderTargetView> rtv;
        check(sc->GetBuffer(0,IID_PPV_ARGS(&back)),"GetBuffer");
        D3D11_TEXTURE2D_DESC desc{};back->GetDesc(&desc);
        expectedW=desc.Width;expectedH=desc.Height;
        check(d->CreateRenderTargetView(back.Get(),nullptr,&rtv),"Create RTV");
        const float black[]={0,0,0,1};ctx->ClearRenderTargetView(rtv.Get(),black);
        // Release test references too before later ResizeBuffers.
        rtv.Reset();
        const auto before=drawCount;
        const bool drawn=renderer_test_draw(sc,flags,tick);
        assert(drawn==shouldDraw);
        assert(drawCount==before+(shouldDraw?1:0));
        ComPtr<ID3D11RenderTargetView> previous;
        ctx->OMGetRenderTargets(1,&previous,nullptr);
        assert(previous.Get()==sentinel.Get());
        // Read a single pixel from the real rendered buffer, not a mock draw list.
        D3D11_TEXTURE2D_DESC rd{};rd.Width=1;rd.Height=1;rd.MipLevels=1;rd.ArraySize=1;
        rd.Format=desc.Format;rd.SampleDesc.Count=1;rd.Usage=D3D11_USAGE_STAGING;
        rd.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> readback;
        check(d->CreateTexture2D(&rd,nullptr,&readback),"Create readback");
        D3D11_BOX src{10,10,0,11,11,1};
        ctx->CopySubresourceRegion(readback.Get(),0,0,0,0,back.Get(),0,&src);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        check(ctx->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped),"Map readback");
        auto* pixel=static_cast<const unsigned char*>(mapped.pData);
        assert(pixel[0]==(shouldDraw?255:0)&&pixel[1]==0&&pixel[2]==0);
        ctx->Unmap(readback.Get(),0);
    }
};

int main() {
    try {
        Window w; Device d;
        auto intro=d.chain(w.h,1280,720);
        d.verify_frame(intro.Get(),100,true);
        assert(initCount==1);
        // Intro is released, then Metro makes a new chain on the same window.
        // Our backend may reuse the device/window but must not pin the old chain.
        intro.Reset();d.ctx->Flush();
        auto menu=d.chain(w.h,2560,1440);
        d.verify_frame(menu.Get(),101,true);
        assert(initCount==1);
        d.verify_frame(menu.Get(),102,false,DXGI_PRESENT_TEST);
        // Same-chain resize must succeed without stale RTV/back-buffer refs.
        check(menu->ResizeBuffers(0,1920,1080,DXGI_FORMAT_UNKNOWN,0),"ResizeBuffers 1080p");
        d.verify_frame(menu.Get(),103,true);
        check(menu->ResizeBuffers(0,2560,1440,DXGI_FORMAT_UNKNOWN,0),"ResizeBuffers 1440p");
        d.verify_frame(menu.Get(),104,true);
        assert(initCount==1);
        // A new chain of equal dimensions must be accepted after the previous stops.
        menu.Reset();d.ctx->Flush();
        auto game=d.chain(w.h,2560,1440);
        d.verify_frame(game.Get(),104+render_surface::stale_ms,true);
        assert(initCount==1);
        // User-hidden HUD stays hidden through replacement, can then be shown again.
        renderer_test_visible(false);
        d.verify_frame(game.Get(),500,false);
        Window w2; Device d2;
        ShowWindow(w.h,SW_HIDE);
        auto second=d2.chain(w2.h,2560,1440);
        d2.verify_frame(second.Get(),501,false);
        assert(initCount==2);
        renderer_test_visible(true);
        d2.verify_frame(second.Get(),502,true);
        // Fail one initialization using the real renderer exception/retry path.
        renderer_test_reset();
        failFonts=true;
        d2.verify_frame(second.Get(),1000,false);
        assert(initCount==3);
        d2.verify_frame(second.Get(),1499,false);
        assert(initCount==3);
        d2.verify_frame(second.Get(),1500,true);
        assert(initCount==4);
        renderer_test_reset();
        // Test the production hook path on real WARP swapchains.
        // In safe mode create the chain BEFORE initialization, then discover
        // methods via the real probe routine and verify deferred activation.
#ifndef METRO_SAFE_HOOK_STARTUP
        assert(start_dxgi_hooks());
#endif
        Window w3; Device d3;
        ComPtr<IDXGIFactory1> liveFactory;
        check(CreateDXGIFactory1(IID_PPV_ARGS(&liveFactory)),"Create live factory");
        auto later=d3.chain(w3.h,1280,720);
        expectedW=1280;expectedH=720;
        auto before=drawCount;
#ifdef METRO_SAFE_HOOK_STARTUP
        assert(start_dxgi_hooks());
        probe_dxgi_hooks();
        check(later->Present(0,0),"Present before queued activation");
        assert(drawCount==before);
        assert(activate_dxgi_hooks());
        assert(activate_dxgi_hooks()); // second call must not patch again
#endif
        check(later->Present(0,0),"Hooked legacy Present");
        assert(drawCount==before+1);
        renderer_test_reset();
        later.Reset();d3.ctx->Flush();
        auto flip=d3.flip_chain(w3.h,1920,1080);
        expectedW=1920;expectedH=1080;
        DXGI_PRESENT_PARAMETERS params{};
        before=drawCount;
        check(flip->Present1(0,0,&params),"Hooked flip Present1");
        assert(drawCount==before+1);
        check(flip->ResizeBuffers(0,2560,1440,DXGI_FORMAT_UNKNOWN,0),"Flip resize 1440p");
        expectedW=2560;expectedH=1440;
        before=drawCount;
        check(flip->Present(0,0),"Hooked flip Present after resize");
        assert(drawCount==before+1);
        renderer_test_reset();
#ifdef METRO_SAFE_HOOK_STARTUP
        std::cout<<"Deferred probe-only batch activation; existing legacy chain + later flip Present1/Present + resize verified\n";
#else
        std::cout<<"Live factory + legacy Present + flip Present1/Present + resize verified\n";
#endif
        std::cout<<"DX11 WARP frames: intro->1440p menu, resize, same-size replacement, new device/window, hidden HUD, retry; pixel and render-target restoration verified\n";
        return 0;
    } catch(const std::exception& e) {
        renderer_test_reset();
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}

