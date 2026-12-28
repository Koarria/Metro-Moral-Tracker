#pragma once
// Compile exactly one language into the DLL. Both variants share all mechanics.
#ifdef METRO_HUD_ENGLISH
#define METRO_TEXT(de, en) en
#else
#define METRO_TEXT(de, en) de
#endif
