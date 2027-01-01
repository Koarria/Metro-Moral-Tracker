# Metro Moral Tracker – Ingame 1.1.4 Universal EN Test 2

Separate English test build for Metro: Last Light Redux, based on the Steam-tested Crash Diagnostic EN Test 2 (5c08c4d48bf6d5ed8f1c4a44d2d3a9b85cedd4c4). All startup and graphics hook improvements remain enabled without diagnostic logging.

- Runtime startup after a successful original DirectInput call, existing live-code guard and a stable visible own-process window for at least one second.
- No global DXGI factory or swap-chain creation hooks; retains DX11 legacy, DX11 flip and DX12 discovery probes.
- Only executable image-backed Present/Present1 methods are prepared, queued and activated in one MinHook activation pass after probe cleanup. If activation reports an error, any partially active detours forward without drawing.
- Diagnostic source, counters and periodic diagnostic snapshots are not compiled in. No diagnosis TXT is created or overwritten.
- Same English HUD, scoring, catalog, memory layout, F9/F10 and INI. No fixed executable hash or storefront check. Existing live-code and data guards remain.

Installation: close Metro, replace the previous Moral Tracker dinput8.dll next to metro.exe, keep the existing INI or use the supplied INI. Test without other mods first.

Build: Windows MSVC x64 Release with -DMETRO_HUD_ENGLISH=ON -DMETRO_SAFE_HOOK_STARTUP=ON -DMETRO_CRASH_DIAGNOSTIC=OFF. Native regression tests (including the delayed window readiness and WARP probe-only batch activation), independent clean builds, PE hardening and package validation precede publication. The build verification also checks that the diagnostic source and compiler definition are absent and that the compiled DLL contains none of the specified diagnostic markers.

The Steam test was of the diagnostic predecessor; the exact non-logging build has not yet been tested in an installed game. Epic and GOG are unconfirmed. MinHook still modifies presentation code; the reduced hook set does not guarantee a crash fix or universal compatibility. DX11 main-campaign rendering only. Unsigned DLL. Do not disable security protections.
