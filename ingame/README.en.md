# Metro Moral Tracker – Ingame v1.1.6 (English / German)

Standalone HUD for the main campaign of **Metro: Last Light Redux** (Windows x64, DirectX 11). No separate program or Steam browser required.

## What's new in 1.1.6

- Fewer antivirus false positives: the HUD uses Windows fonts (Segoe UI, Arial/Tahoma as fallback) instead of an embedded font.
- Disabled unused UI library features and added version information.

## What's new in 1.1.5

- Updated DirectInput forwarding: verify the Windows module and export locations, bound recursive calls, and attempt real alternate DirectInput8 object creation if needed.
- Delayed startup after successful outermost DirectInput call and a stable visible game window. Present/Present1 hooks only; retains all three graphics discovery paths and batched activation.
- No fixed executable hash, storefront, on-disk PE header or version check. The metro.exe basename guard and existing live-code, pointer, campaign, ledger and stability checks remain.
- No diagnostic logger, status counters or diagnostic report in the compiled release DLL. Existing HUD features, moral data, hotkeys and configuration remain unchanged.

The underlying Crash Diagnostic Test 3 was successfully tested in-game on Steam and Epic. The Epic tester also reported success with their three other mods. The final logging-free binaries receive separate automated verification; GOG remains untested. No general guarantee of third-party mod compatibility.

## Installation

1. Close Metro.
2. Download and extract **one** language ZIP.
3. Copy dinput8.dll and MetroMoralTracker.ini next to metro.exe. Replace only a previous Moral Tracker DLL; keep your existing configured INI. Do not overwrite another mod's dinput8.dll.
4. Start Metro and load a save.

To change language, close Metro and replace only the tracker DLL. To uninstall, close Metro and remove only the installed tracker DLL and INI. Never remove Windows system files.

## Controls and settings

- Live moral points, positive/negative events, chapter, threshold of 110 and remaining-point forecast.
- F9: toggle chapter hints (hidden by default).
- F10: toggle the HUD.
- For small viewports with a long list, hold Ctrl + Up/Down to scroll.

```ini
[Hotkeys]
ToggleHints=F9
ToggleHUD=F10

[HUD]
Position=TopLeft
```

TopLeft or TopRight for both HUD views. One key per action: F1–F24, A–Z, 0–9, Insert, Delete, Home, End, PageUp, PageDown, Numpad0–Numpad9, Esc, Tab, Enter, Backspace, Space, arrow keys, Pause or numpad operators. Invalid or conflicting keys fall back to the existing defaults. Restart Metro after editing; select unused keys. The tracker does not block game input.

## Compatibility and build

Metro: Last Light Redux main campaign, Windows x64, DX11 HUD only. DX12 is discovery only. If the required live references are not found within five minutes, no overlay hooks are installed. Do not copy to other games. GOG is not verified. The moral catalog and optimistic forecast (not a guarantee) are unchanged; some event assignments are provisional. Earlier Facility/Revolution and render-surface fixes remain.

MSVC x64 Release: METRO_SAFE_HOOK_STARTUP=ON, METRO_CRASH_DIAGNOSTIC=OFF, METRO_HUD_ENGLISH=ON for EN or OFF for DE. Both languages receive native DirectInput/DX11 tests, localization parity, two independently compiled DLLs, PE hardening and exact package validation. The verification checks that diagnostic code and fixed old EXE hashes are absent from the compiled DLL. Both ZIPs have only DLL and INI, with third-party notices appended as INI comments. Unsigned DLL; do not disable security protections.
