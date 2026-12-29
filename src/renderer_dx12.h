#pragma once
#include <windows.h>
#include <dxgi1_4.h>
#include <d3d12.h>
#include "hotkeys.h"

// Initialize renderer configuration, never hooks from DllMain.
void renderer_configure(const hotkeys::Settings& settings);
struct FrameResult { unsigned long long ticket=0; bool drawn=false; };
FrameResult renderer_present(IDXGISwapChain* chain, UINT flags) noexcept;
void renderer_present_result(FrameResult result, HRESULT hr) noexcept;
// Releases completed overlay resources before resize/fullscreen. Never retains
// the swapchain or a backbuffer. A failed drain suppresses overlay submissions.
void renderer_transition_begin(IDXGISwapChain* chain) noexcept;
void renderer_transition_end() noexcept;
void renderer_attach_queue(IDXGISwapChain* chain,IUnknown* queue) noexcept;
void renderer_resize_queues(IDXGISwapChain3* chain,UINT count,IUnknown* const* queues) noexcept;
void renderer_color_space(IDXGISwapChain3* chain,DXGI_COLOR_SPACE_TYPE color) noexcept;
bool start_dxgi_hooks() noexcept;
void probe_dx12_hooks() noexcept;

#ifdef METRO_RENDERER_TEST
struct RendererTestStats {unsigned long long generation,submissions;UINT width,height;bool layout_fits;unsigned positive,negative;float hint_body_pixels;};
RendererTestStats renderer_test_stats();
void renderer_test_hints(bool visible);
#endif
