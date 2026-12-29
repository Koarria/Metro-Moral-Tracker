#pragma once
#include "tracker_core.h"
#include "hotkeys.h"
#include <imgui.h>
void hud_load_fonts(ImFont*& regular,ImFont*& bold);
void hud_draw_m02(const tracker::View&,const hotkeys::Settings&,bool details,float width,float height,bool hdr,ImFont*,ImFont*);
