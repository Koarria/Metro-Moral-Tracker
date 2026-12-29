#pragma once
#include "tracker_core.h"
#include "hotkeys.h"
#include "hint_state.h"
#include <imgui.h>
namespace hud {
struct LayoutReport {unsigned positive=0,negative=0;float body_pixels=0;bool fits=true;};
}
void hud_load_fonts(ImFont*& regular,ImFont*& bold);
hud::LayoutReport hud_draw_m04(const tracker::View&,const hotkeys::Settings&,const hud::Hints&,float width,float height,bool hdr,ImFont*,ImFont*);
