#pragma once
#include "tracker_core.h"
void tracker_start() noexcept;
tracker::View tracker_view();
#ifdef METRO_RENDERER_TEST
void tracker_test_view(const tracker::View&);
#endif
