#pragma once
#include "tracker.h"
#include "hotkeys.h"
void hud_init_fonts(const hotkeys::Keys& keys={},hotkeys::HudPosition position=hotkeys::HudPosition::topLeft);
void hud_draw(const TrackerView& view,bool showHints,float scroll);
