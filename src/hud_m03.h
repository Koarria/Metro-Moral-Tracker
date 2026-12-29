#pragma once
#include "tracker_core.h"
#include "hotkeys.h"
#include "hint_state.h"
#include <imgui.h>
void hud_load_fonts(ImFont*& regular,ImFont*& bold);
void hud_draw_m03(const tracker::View&,const hotkeys::Settings&,const hud::Hints&,float width,float height,bool hdr,ImFont*,ImFont*);
