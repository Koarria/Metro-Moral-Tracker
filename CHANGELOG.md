# Metro Moral Tracker 1.4.1

## In-game HUD: renderer transition fix (DE and EN)

- Fix permanent binding to the first swap chain (e.g. the intro video). Reacquire a usable DirectX 11 swap chain after a renderer transition, favoring the focused game window and avoiding rapid switching between concurrent surfaces.
- Rebuild the overlay backend on a device/window change and retry failed initialization instead of disabling it for the rest of the session.
- Use actual back-buffer dimensions for HUD scaling, including 1440p and resolution changes.
- Preserve visibility, F9/F10 state, HUD placement, moral data and both translations. No log files.
- Added deterministic surface-selection tests and a Windows DirectX 11 WARP rendering regression test (real back buffers, pixel checks, resize and backend recovery). This does not substitute for a live test of the affected Metro installation.

The reported intro-to-menu disappearance is the reason for this release. The known code defect is addressed; the fix has not yet been confirmed on the affected player's PC. No resolution change is required by the mod.

## Downloads

All four standalone downloads in one Windows x64 release:

| File | Purpose |
| --- | --- |
| `Metro_Moral_Tracker.exe` | Existing desktop tracker (German) |
| `Metro_Moral_Tracker_Steam_Overlay.exe` | Existing Steam browser overlay (German) |
| `Metro_Moral_Tracker_Ingame_DE.zip` | Native DirectX 11 in-game HUD (German) |
| `Metro_Moral_Tracker_Ingame_EN.zip` | Fully English native DirectX 11 in-game HUD |

The English edition includes the complete interface, all 150 moral event hints, five chapter notes, forecast, warnings and hotkey labels. Both in-game language builds share the same points logic and event IDs; the German edition's texts and behavior have been preserved. No tracker log files are created.

Install only one in-game language. Close the game, extract the desired ZIP, and copy `dinput8.dll` and `MetroMoralTracker.ini` next to `metro.exe`. To switch languages, replace only the tracker DLL with the other edition while the game is closed and keep your custom INI. Do not overwrite another mod's dinput8.dll.

- [English in-game instructions](https://github.com/Koarria/Metro-Moral-Tracker/blob/main/ingame/README.en.md)
- [German in-game instructions](https://github.com/Koarria/Metro-Moral-Tracker/blob/main/ingame/README.md)

The two external EXEs are functionally unchanged. All four downloads are built, tested and checksummed together. Previous releases are retained.
