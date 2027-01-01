#pragma once
#include <dxgi.h>
#include <cstdint>
#include "hotkeys.h"

struct RendererFrame {
    std::uint64_t ticket=0;
    bool drawn=false;
};
// Configure before any hook can call the rendering backend.
void renderer_configure(const hotkeys::Settings& config);
RendererFrame renderer_draw(IDXGISwapChain* sc,UINT flags,std::uint64_t now);
void renderer_report(RendererFrame frame,HRESULT hr);
// Factory observation and the existing three fallback probes are independent.
bool start_dxgi_hooks() noexcept;
void probe_dxgi_hooks() noexcept;

#ifdef METRO_SAFE_HOOK_STARTUP
// Prepare all methods while probes run; activate exactly once after releasing them.
bool activate_dxgi_hooks() noexcept;
#ifdef METRO_CRASH_DIAGNOSTIC
void report_dxgi_status() noexcept;
#endif
#endif
