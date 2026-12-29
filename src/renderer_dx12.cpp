#define WIN32_LEAN_AND_MEAN
#include "renderer_dx12.h"
#include "diagnostics.h"
#include "render_surface.h"
#include "frame_ring.h"
#include <wrl/client.h>
#include <imgui.h>
#include <imgui_impl_dx12.h>
#include <imgui_impl_win32.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <cstdint>
#include <limits>

using Microsoft::WRL::ComPtr;
namespace {
// Local private-data keys; the game/swapchain owns the association's lifetime.
// No process-wide list of possibly stale swapchain pointers.
constexpr GUID queue_key{0xb3de1a48,0x2148,0x4ab6,{0x8c,0x16,0x36,0x14,0x7d,0xaf,0x5c,0x21}};
constexpr GUID color_key{0x934e46e0,0x3e9f,0x4e39,{0xb7,0x31,0xc1,0xb7,0xc9,0x46,0xca,0x53}};
std::atomic<unsigned> notices{0};
void once(unsigned bit,const char* msg) {
    if(!(notices.fetch_or(bit)&bit))diagnostic("%s",msg);
}
template<class T> ComPtr<IUnknown> identity(T* p) {
    ComPtr<IUnknown> result;
    if(p)p->QueryInterface(IID_PPV_ARGS(&result));
    return result;
}
bool same_object(IUnknown* a,IUnknown* b) {
    auto x=identity(a),y=identity(b);return x && y && x.Get()==y.Get();
}
ComPtr<ID3D12CommandQueue> direct_queue(IUnknown* u) {
    ComPtr<ID3D12CommandQueue> q;
    if(u && SUCCEEDED(u->QueryInterface(IID_PPV_ARGS(&q)))){
        const auto desc=q->GetDesc();
        if(desc.Type==D3D12_COMMAND_LIST_TYPE_DIRECT && desc.NodeMask<=1)return q;
    }
    return {};
}
ComPtr<ID3D12CommandQueue> attached_queue(IDXGISwapChain* s,ID3D12Device* d) {
    IUnknown* raw=nullptr;UINT bytes=sizeof(raw);
    if(FAILED(s->GetPrivateData(queue_key,&bytes,&raw))||bytes!=sizeof(raw)||!raw)return {};
    ComPtr<IUnknown> holder;holder.Attach(raw); // GetPrivateData AddRef's interface.
    auto q=direct_queue(holder.Get());
    ComPtr<ID3D12Device> qdev;
    if(!q||FAILED(q->GetDevice(IID_PPV_ARGS(&qdev)))||!same_object(qdev.Get(),d))return {};
    return q;
}
bool usable_window(HWND w) {return w && IsWindow(w) && IsWindowVisible(w) && !IsIconic(w);}
bool focused_window(HWND w,HWND fg){return fg && (w==fg||IsChild(fg,w));}
const char* format_name(DXGI_FORMAT f) {
    switch(f) {
    case DXGI_FORMAT_R8G8B8A8_UNORM:return "RGBA8";
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:return "RGBA8 sRGB";
    case DXGI_FORMAT_B8G8R8A8_UNORM:return "BGRA8";
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:return "BGRA8 sRGB";
    case DXGI_FORMAT_R10G10B10A2_UNORM:return "RGB10";
    case DXGI_FORMAT_R16G16B16A16_FLOAT:return "RGBA16F";
    default:return nullptr;
    }
}
DXGI_COLOR_SPACE_TYPE color_space(IDXGISwapChain* s,DXGI_FORMAT format) {
    DXGI_COLOR_SPACE_TYPE c{};UINT sz=sizeof(c);
    if(SUCCEEDED(s->GetPrivateData(color_key,&sz,&c))&&sz==sizeof(c))return c;
    // Without a SetColorSpace1 observation, treat RGB10/float only as likely HDR.
    return format==DXGI_FORMAT_R10G10B10A2_UNORM?DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020:
           format==DXGI_FORMAT_R16G16B16A16_FLOAT?DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709:
                                                 DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709;
}
struct Key {
    render_surface::Key surface{};
    std::uintptr_t queue=0;
    UINT width=0,height=0,buffers=0;
    DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
    DXGI_COLOR_SPACE_TYPE color=DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709;
    bool operator==(const Key& r) const {
        return surface==r.surface&&queue==r.queue&&width==r.width&&height==r.height&&
               buffers==r.buffers&&format==r.format&&color==r.color;
    }
};
struct Slot {
    ComPtr<ID3D12CommandAllocator> alloc;
    ComPtr<ID3D12GraphicsCommandList> list;
};
struct Backend {
    Key key{};
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12DescriptorHeap> rtv,srv;
    ComPtr<ID3D12Fence> fence;
    std::array<Slot,frame_ring::max_slots> slots{};
    frame_ring::Ring ring;
    UINT rtv_stride=0;
    std::uint64_t next_fence=1;
    ImGuiContext* gui=nullptr;
    bool win32=false,dx12=false,ready=false,unsafe=false,invalidated=false;
    // Deliberately never destructed at process-detach under loader lock.
    bool removed() const {return device && FAILED(device->GetDeviceRemovedReason());}
    bool idle() const {
        if(removed())return true;
        if(unsafe)return false;
        return !fence||ring.last()==0||fence->GetCompletedValue()>=ring.last();
    }
    bool drain(DWORD timeout) {
        if(idle())return true;
        if(unsafe||!fence)return false;
        const auto start=GetTickCount64();
        do {
            if(idle())return true;
            Sleep(1);
        } while(GetTickCount64()-start<timeout);
        return idle();
    }
    void reset() {
        // Caller must verify idle (or removed device), except partial init
        // before any draw. Never keep a swapchain/backbuffer reference.
        if(gui) {
            ImGui::SetCurrentContext(gui);
            if(dx12)ImGui_ImplDX12_Shutdown();
            if(win32)ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext(gui);
        }
        gui=nullptr; win32=dx12=ready=unsafe=invalidated=false;
        for(auto& slot:slots){slot.list.Reset();slot.alloc.Reset();}
        rtv.Reset();srv.Reset();fence.Reset();queue.Reset();device.Reset();
        key={};rtv_stride=0;next_fence=1;ring={};
    }
    bool init(const Key& k, ID3D12Device* d,ID3D12CommandQueue* q,HWND window) {
        key=k;device=d;queue=q;
        if(!ring.configure(k.buffers))return false;
        D3D12_DESCRIPTOR_HEAP_DESC desc{};
        desc.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;desc.NumDescriptors=k.buffers;
        if(FAILED(d->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&rtv))))return false;
        rtv_stride=d->GetDescriptorHandleIncrementSize(desc.Type);
        desc.Type=D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        desc.NumDescriptors=1;desc.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        if(FAILED(d->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&srv)))||
           FAILED(d->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence))))return false;
        for(UINT i=0;i<k.buffers;++i){
            auto& s=slots[i];
            if(FAILED(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&s.alloc)))||
               FAILED(d->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,s.alloc.Get(),nullptr,IID_PPV_ARGS(&s.list)))||
               FAILED(s.list->Close()))return false;
        }
        IMGUI_CHECKVERSION();
        gui=ImGui::CreateContext();
        if(!gui)return false;
        ImGui::SetCurrentContext(gui);
        auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;
        io.Fonts->AddFontDefault();
        win32=ImGui_ImplWin32_Init(window);
        if(!win32)return false;
        ImGui_ImplDX12_InitInfo info{};
        info.Device=d;info.CommandQueue=q;info.NumFramesInFlight=int(k.buffers);
        info.RTVFormat=k.format;info.DSVFormat=DXGI_FORMAT_UNKNOWN;info.SrvDescriptorHeap=srv.Get();
        // Dear ImGui v1.91.9b allocates exactly one font descriptor.
        info.SrvDescriptorAllocFn=[](ImGui_ImplDX12_InitInfo* i,D3D12_CPU_DESCRIPTOR_HANDLE* cpu,
                                            D3D12_GPU_DESCRIPTOR_HANDLE* gpu) {
            *cpu=i->SrvDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
            *gpu=i->SrvDescriptorHeap->GetGPUDescriptorHandleForHeapStart();
        };
        info.SrvDescriptorFreeFn=[](ImGui_ImplDX12_InitInfo*,D3D12_CPU_DESCRIPTOR_HANDLE,D3D12_GPU_DESCRIPTOR_HANDLE){};
        dx12=ImGui_ImplDX12_Init(&info);
        ready=dx12&&ImGui_ImplDX12_CreateDeviceObjects();
        return ready;
    }
};
struct State {
    std::mutex mutex;
    render_surface::Selection selection;
    render_surface::Retry retry;
    Backend backend;
    hotkeys::Settings settings{};
    bool visible=true,details=false,hud_down=false,hints_down=false;
    unsigned transitions=0;
    std::uint64_t generation=0,frames=0,submissions=0;
};
State& state(){static State* value=new State;return *value;}
ImU32 text_color(bool hdr,bool green=false) {
    // M01 readability only, not a calibrated HDR UI. PQ conservative brightness.
    if(hdr)return green?IM_COL32(122,149,111,255):IM_COL32(145,145,145,255);
    return green?IM_COL32(179,227,136,255):IM_COL32(237,242,241,255);
}
void draw_hud(State& s,const Key& k) {
    float scale=std::min(std::clamp(k.height/1080.f,.85f,2.5f),float(k.width)/470.f);
    const float w=430*scale,h=(s.details?125:89)*scale,margin=18*scale;
    const float x=s.settings.position==hotkeys::HudPosition::topRight?
        std::max(margin,float(k.width)-w-margin):margin;
    const float y=margin;
    const bool hdr=k.color==DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
    ImDrawList* dl=ImGui::GetForegroundDrawList();
    const float font=16*scale;
    dl->AddRectFilled(ImVec2(x,y),ImVec2(x+w,y+h),hdr?IM_COL32(20,20,20,255):IM_COL32(17,24,24,240),4*scale);
    dl->AddRect(ImVec2(x,y),ImVec2(x+w,y+h),text_color(hdr,true),4*scale,0,1.5f*scale);
    auto label=[&](float yy,ImU32 c,const char* msg){
        dl->AddText(ImGui::GetFont(),font,ImVec2(x+12*scale,y+yy*scale),c,msg);
    };
    char line[180]{};
    label(10,text_color(hdr,true),"METRO EXODUS  |  DX12 TEST M01");
    snprintf(line,sizeof(line),"%u x %u  |  %s  |  Frame %llu",k.width,k.height,format_name(k.format),
             static_cast<unsigned long long>(s.frames));
    label(31,text_color(hdr),line);
    auto help=hotkeys::label(s.settings.keys.hints)+" Details  |  "+hotkeys::label(s.settings.keys.hud)+" HUD";
    label(53,text_color(hdr),help.c_str());
    if(s.details) {
        snprintf(line,sizeof(line),"Renderer-Start %llu  |  Puffer %u",static_cast<unsigned long long>(s.generation),k.buffers);
        label(76,text_color(hdr,true),line);
        label(98,text_color(hdr),"Moralpunkte folgen in M02");
    }
}
FrameResult draw(State& s,IDXGISwapChain* sc,UINT flags) {
    if((flags&DXGI_PRESENT_TEST)||(flags&DXGI_PRESENT_DO_NOT_WAIT)||s.transitions)return {};
    DXGI_SWAP_CHAIN_DESC desc{};
    if(FAILED(sc->GetDesc(&desc))||!usable_window(desc.OutputWindow))return {};
    DWORD pid=0;GetWindowThreadProcessId(desc.OutputWindow,&pid);
    if(pid!=GetCurrentProcessId())return {};
    ComPtr<IDXGISwapChain3> sc3;
    ComPtr<ID3D12Device> device;
    if(FAILED(sc->QueryInterface(IID_PPV_ARGS(&sc3)))||FAILED(sc->GetDevice(IID_PPV_ARGS(&device))))return {};
    auto queue=attached_queue(sc,device.Get());
    if(!queue){once(1,"DX12 Present gesehen, aber echte Queue noch nicht zugeordnet (warte auf neue Swapchain/ResizeBuffers1).");return {};}
    auto chain_id=identity(sc),dev_id=identity(device.Get()),q_id=identity(queue.Get());
    if(!chain_id||!dev_id||!q_id)return {};
    auto index=sc3->GetCurrentBackBufferIndex();
    if(desc.BufferCount<2||desc.BufferCount>frame_ring::max_slots||index>=desc.BufferCount)return {};
    ComPtr<ID3D12Resource> back;
    if(FAILED(sc->GetBuffer(index,IID_PPV_ARGS(&back))))return {};
    auto bd=back->GetDesc();
    if(bd.Width<260||bd.Width>16384||bd.Height<200||bd.Height>16384||bd.SampleDesc.Count!=1||
       !format_name(bd.Format)||bd.Dimension!=D3D12_RESOURCE_DIMENSION_TEXTURE2D)return {};
    const HWND fg=GetForegroundWindow();
    const bool focused=focused_window(desc.OutputWindow,fg);
    const render_surface::Candidate candidate{
        {reinterpret_cast<std::uintptr_t>(chain_id.Get()),reinterpret_cast<std::uintptr_t>(desc.OutputWindow),
          reinterpret_cast<std::uintptr_t>(dev_id.Get())},bd.Width*bd.Height,focused};
    const HWND previous=reinterpret_cast<HWND>(s.selection.key().window);
    if(!s.selection.accepts(candidate,GetTickCount64(),usable_window(previous),focused_window(previous,fg))||
       !s.retry.allowed(candidate.key,GetTickCount64()))return {};
    const Key k{candidate.key,reinterpret_cast<std::uintptr_t>(q_id.Get()),UINT(bd.Width),bd.Height,
                desc.BufferCount,bd.Format,color_space(sc,bd.Format)};
    auto& b=s.backend;
    if(b.invalidated||!b.ready||!(b.key==k)||b.removed()){
        if(!b.idle())return {}; // transition, no per-frame GPU wait
        b.reset();
        if(!b.init(k,device.Get(),queue.Get(),desc.OutputWindow)){
            diagnostic("DX12 Backend-Initialisierung fehlgeschlagen (Format=%u).",unsigned(k.format));
            b.reset();s.selection.invalidate();s.retry.failed(candidate.key,GetTickCount64());return {};
        }
        s.retry.clear();++s.generation;
        diagnostic("DX12 HUD aktiv: Renderer %llu, %ux%u, Format %u, Farbraum %u, Puffer %u.",
                  static_cast<unsigned long long>(s.generation),k.width,k.height,unsigned(k.format),unsigned(k.color),k.buffers);
    }
    const bool h=(GetAsyncKeyState(s.settings.keys.hud)&0x8000)!=0;
    const bool d=(GetAsyncKeyState(s.settings.keys.hints)&0x8000)!=0;
    if(hotkeys::pressed(s.hud_down,h,focused))s.visible=!s.visible;
    if(hotkeys::pressed(s.hints_down,d,focused))s.details=!s.details;
    if(!s.visible)return {s.selection.mark_ready(candidate,GetTickCount64()),false};
    if(b.unsafe||!b.ring.ready(b.fence->GetCompletedValue()))return {s.selection.mark_ready(candidate,GetTickCount64()),false};
    const auto slot_index=b.ring.slot();
    auto& slot=b.slots[slot_index];
    if(FAILED(slot.alloc->Reset())||FAILED(slot.list->Reset(slot.alloc.Get(),nullptr))){
        b.invalidated=true;return {};
    }
    ImGui::SetCurrentContext(b.gui);
    ImGui_ImplDX12_NewFrame();ImGui_ImplWin32_NewFrame();
    auto& io=ImGui::GetIO();
    io.DisplaySize=ImVec2(float(k.width),float(k.height));io.DisplayFramebufferScale=ImVec2(1,1);
    ImGui::NewFrame();
    ++s.frames;draw_hud(s,k);
    ImGui::Render();
    // Descriptor slot follows submission order (not DXGI buffer index); it
    // must not be overwritten while this frame is in flight.
    auto handle=b.rtv->GetCPUDescriptorHandleForHeapStart();
    handle.ptr+=SIZE_T(slot_index)*b.rtv_stride;
    device->CreateRenderTargetView(back.Get(),nullptr,handle);
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource=back.Get();
    barrier.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore=D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter=D3D12_RESOURCE_STATE_RENDER_TARGET;
    slot.list->ResourceBarrier(1,&barrier);
    slot.list->OMSetRenderTargets(1,&handle,FALSE,nullptr);
    ID3D12DescriptorHeap* heaps[]={b.srv.Get()};
    slot.list->SetDescriptorHeaps(1,heaps);
    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(),slot.list.Get());
    std::swap(barrier.Transition.StateBefore,barrier.Transition.StateAfter);
    slot.list->ResourceBarrier(1,&barrier);
    if(FAILED(slot.list->Close())){b.invalidated=true;return {};}
    ID3D12CommandList* lists[]={slot.list.Get()};
    queue->ExecuteCommandLists(1,lists);
    const auto fence_value=b.next_fence++;
    if(FAILED(queue->Signal(b.fence.Get(),fence_value))||!b.ring.submitted(fence_value)){
        // Work was submitted but retirement cannot be verified. No reuse
        // or destruction of these resources unless the device is removed.
        b.unsafe=true;b.invalidated=true;
        once(2,"DX12 Fence fehlgeschlagen: HUD zur Sicherheit deaktiviert.");
        return {};
    }
    ++s.submissions;
    return {s.selection.mark_ready(candidate,GetTickCount64()),true};
}
}

void renderer_configure(const hotkeys::Settings& settings){
    auto& s=state();std::lock_guard<std::mutex> lock(s.mutex);s.settings=settings;
}
FrameResult renderer_present(IDXGISwapChain* sc,UINT flags) noexcept {
    try {
        auto& s=state();std::lock_guard<std::mutex> lock(s.mutex);
        try{return draw(s,sc,flags);}catch(...){
            s.backend.invalidated=true;s.selection.invalidate();
            once(4,"DX12 HUD Fehler: Backend wird neu initialisiert.");return {};
        }
    } catch(...){return {};}
}
void renderer_present_result(FrameResult r,HRESULT hr) noexcept {
    if(!r.ticket||hr==S_OK)return;
    try{auto& s=state();std::lock_guard<std::mutex> lock(s.mutex);
        s.selection.report(r.ticket,false);
    }catch(...){}
}
void renderer_transition_begin(IDXGISwapChain* chain) noexcept {
    try{
        auto& s=state();std::lock_guard<std::mutex> lock(s.mutex);
        ++s.transitions;
        auto id=identity(chain);
        if(id && s.backend.key.surface.chain==reinterpret_cast<std::uintptr_t>(id.Get())){
            s.backend.invalidated=true;s.selection.invalidate();s.retry.clear();
            // The game is already making a rare rendering transition, never
            // wait in ordinary Present. No lingering backbuffer COM refs.
            if(s.backend.drain(1000)){
                s.backend.reset();
                diagnostic("DX12 Oberflaechenwechsel: Backend freigegeben.");
            }else once(8,"DX12 Wechsel: GPU noch belegt; HUD wartet auf Abschluss.");
        }
    }catch(...){}
}
void renderer_transition_end() noexcept {
    try{auto& s=state();std::lock_guard<std::mutex> lock(s.mutex);if(s.transitions)--s.transitions;}catch(...){}
}
void renderer_attach_queue(IDXGISwapChain* chain,IUnknown* u) noexcept {
    if(!chain)return;
    try {
        auto q=direct_queue(u);
        ComPtr<ID3D12Device> qdev,scdev;
        if(!q||FAILED(q->GetDevice(IID_PPV_ARGS(&qdev)))||
           FAILED(chain->GetDevice(IID_PPV_ARGS(&scdev)))||!same_object(qdev.Get(),scdev.Get()))return;
        if(SUCCEEDED(chain->SetPrivateDataInterface(queue_key,q.Get())))
            diagnostic("DX12 Swapchain mit echter Direct Queue verknuepft.");
    }catch(...){}
}
void renderer_resize_queues(IDXGISwapChain3* chain,UINT count,IUnknown* const* qs) noexcept {
    if(!chain)return;
    try{
        // No new queues specified: keep the previously proven association
        // only if the caller requests the same count and supplies no array.
        if(!count&&!qs)return;
        // Never read beyond the explicit array length. Clear any old
        // association before attempting to bind a replacement.
        chain->SetPrivateDataInterface(queue_key,nullptr);
        // Multi-queue/AFR is unsupported in M01. Never guess which is safe.
        if(count>=2&&count<=frame_ring::max_slots&&qs){
            auto first=direct_queue(qs[0]);
            bool same=bool(first);
            for(UINT i=1;same&&i<count;++i)same=same_object(first.Get(),qs[i]);
            if(same){renderer_attach_queue(chain,first.Get());return;}
        }
        diagnostic("ResizeBuffers1: keine eindeutige Direct Queue; HUD wartet.");
    }catch(...){}
}
void renderer_color_space(IDXGISwapChain3* chain,DXGI_COLOR_SPACE_TYPE color) noexcept {
    if(chain)chain->SetPrivateData(color_key,sizeof(color),&color);
}

#ifdef METRO_RENDERER_TEST
RendererTestStats renderer_test_stats(){
    auto& s=state();std::lock_guard<std::mutex> lock(s.mutex);
    return {s.generation,s.submissions,s.backend.key.width,s.backend.key.height};
}
#endif
