// One focused smoke test using the real DXGI hooks and the real DX12 backend.
// No game needed. Skip only when an interactive desktop / WARP is unavailable.
#define WIN32_LEAN_AND_MEAN
#include "renderer_dx12.h"
#include "tracker_win.h"
#include <wrl/client.h>
#include <cstdio>
#include <cassert>
using Microsoft::WRL::ComPtr;
static bool flush(ID3D12Device* d,ID3D12CommandQueue* q){
    ComPtr<ID3D12Fence> f;
    if(FAILED(d->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&f))))return false;
    auto event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!event)return false;
    const bool success=SUCCEEDED(q->Signal(f.Get(),1))&&SUCCEEDED(f->SetEventOnCompletion(1,event))&&
        WaitForSingleObject(event,10000)==WAIT_OBJECT_0;
    CloseHandle(event);return success;
}
static HWND window(){
    HWND w=CreateWindowExW(0,L"STATIC",L"Metro Exodus M03 WARP test",WS_OVERLAPPEDWINDOW,
        20,20,800,600,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(w){ShowWindow(w,SW_SHOW);UpdateWindow(w);}
    return w;
}
static void pump(){
    MSG message;
    while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){
        TranslateMessage(&message);DispatchMessageW(&message);
    }
}
static ComPtr<IDXGISwapChain1> chain(IDXGIFactory2* f,ID3D12CommandQueue* q,HWND w,UINT width,UINT height){
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width=width;desc.Height=height;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount=2;desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<IDXGISwapChain1> sc;
    f->CreateSwapChainForHwnd(q,w,&desc,nullptr,nullptr,&sc);return sc;
}
static bool present_and_check(IDXGISwapChain1* sc,ID3D12Device* d,ID3D12CommandQueue* q,UINT w,UINT h,unsigned long long previous){
    for(int i=0;i<5;++i){
        pump();
        if(FAILED(sc->Present(0,0))||!flush(d,q))return false;
    }
    const auto stats=renderer_test_stats();
    if(stats.submissions<=previous||stats.width!=w||stats.height!=h||!stats.layout_fits){
        std::fprintf(stderr,"HUD did not submit / wrong buffer dimensions: %llu, %ux%u\n",stats.submissions,stats.width,stats.height);
        return false;
    }
    return true;
}
int main(){
    HWND w=window();
    if(!w||!IsWindowVisible(w)){if(w)DestroyWindow(w);return 77;}
    ComPtr<IDXGIFactory4> f;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<ID3D12Device> d;
    ComPtr<ID3D12CommandQueue> q;
    D3D12_COMMAND_QUEUE_DESC qd{};qd.Type=D3D12_COMMAND_LIST_TYPE_DIRECT;
    if(FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))||FAILED(f->EnumWarpAdapter(IID_PPV_ARGS(&adapter)))||
       FAILED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d)))||
       FAILED(d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)))){
        DestroyWindow(w);return 77;
    }
    // Real factory exists already; startup probe installs its implementations.
    renderer_configure({});
    if(!start_dxgi_hooks())return 1;
    auto sc=chain(f.Get(),q.Get(),w,640,480);
    if(!sc||!present_and_check(sc.Get(),d.Get(),q.Get(),640,480,0))return 2;
    const auto old=renderer_test_stats();
    tracker::Snapshot sample;sample.level="m3/12_valley";sample.player=0x100000;sample.records={{10,0},{10,0},{-5,0}};
    sample.achievements_valid=true;sample.markers.fill(tracker::Presence::absent);
    sample.markers[0]=sample.markers[1]=tracker::Presence::present;
    auto view=tracker::model(sample);
    view.tasks.valid=true;view.tasks.marks["wolf"]={tracker::Mark::done,{10},1,false};
    view.tasks.marks["camp_1"]={tracker::Mark::likely,{10},1,false};
    view.tasks.marks["wolf_harm"]={tracker::Mark::deduction,{-5},1,false};
    tracker_test_view(view);
    renderer_test_hints(true,0);
    if(FAILED(sc->ResizeBuffers(3,1920,1080,DXGI_FORMAT_R8G8B8A8_UNORM,0))||
       !present_and_check(sc.Get(),d.Get(),q.Get(),1920,1080,old.submissions))return 3;
    auto changed=renderer_test_stats();
    renderer_test_hints(true,2);
    if(changed.generation<=old.generation)return 4;
    sc.Reset();DestroyWindow(w);
    HWND w2=window();if(!w2)return 5;
    // Another real swapchain and queue; not the original dummy queue.
    ComPtr<ID3D12CommandQueue> q2;
    if(FAILED(d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q2))))return 6;
    auto sc2=chain(f.Get(),q2.Get(),w2,2560,1440);
    if(!sc2||!present_and_check(sc2.Get(),d.Get(),q2.Get(),2560,1440,changed.submissions))return 7;
    const auto newest=renderer_test_stats();
    if(newest.generation<=changed.generation)return 8;
    sc2.Reset();DestroyWindow(w2);
    std::printf("DX12 real WARP rendering: %llu submissions, %llu backend generations.\n",newest.submissions,newest.generation);
    return 0;
}
