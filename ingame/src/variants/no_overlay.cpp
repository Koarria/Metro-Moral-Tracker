// TEST ONLY: removes all DXGI hooks and therefore the HUD.
#include "../renderer.h"
bool start_dxgi_hooks() noexcept { return false; }
void probe_dxgi_hooks() noexcept {}
bool activate_dxgi_hooks() noexcept { return false; }
