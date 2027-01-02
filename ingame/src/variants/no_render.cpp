// TEST ONLY: hooks stay, nothing is drawn.
#include "../renderer.h"
void renderer_configure(const hotkeys::Settings&) {}
RendererFrame renderer_draw(IDXGISwapChain*, UINT, std::uint64_t) { return {}; }
void renderer_report(RendererFrame, HRESULT) {}
