# Metro Moral Tracker – In-game HUD 1.1.4 (Epic EN test 1)

**Experimental Epic Games build.** Based on the existing Steam in-game release 1.1.4, with the verified Epic executable hash in the strict authorization check. The supplied compatibility diagnostic reported the same root, code signatures and runtime ledger layout. Actual in-game rendering and live updates on Epic are still untested.

**New in 1.1.4:** Control Flow Guard, pinned library commits and two-build DLL comparison. Separate startup and DXGI discovery as in the Exodus mod, retaining the DX11 HUD and all three existing FSR discovery paths. The M02 gameplay test, including repeated graphics settings changes, was successful. The regular CI build checks these security properties and identical DLL output from two independent build directories before publication.

**New in 1.1.3:** six Facility hints confirmed in gameplay, including conversation order and the first +2 storage bonus at the cold storage exit. Replace only your tracker DLL and retain your existing INI.

**New in 1.1.2:** revised Revolution hints in route order; points and HUD behavior are unchanged. Two conversation mappings and the secret trigger remain provisional.

A standalone English in-game HUD for the main campaign of **Metro: Last Light Redux** on 64-bit Windows (DirectX 11). No separate tracker or Steam browser is needed.

## Installation

1. Close the game.
2. Download and extract `Metro_Moral_Tracker_Ingame_Epic_EN_Test1.zip` from the [separate Epic test release](https://github.com/Koarria/Metro-Moral-Tracker/releases/tag/ingame-epic-en-v1.1.4-test1).
3. Copy `dinput8.dll` and `MetroMoralTracker.ini` into the game directory, next to `metro.exe`. Do not overwrite another mod's dinput8.dll. Back up your previous tracker DLL before replacing it.
4. Keep your existing personalized tracker INI if you have one. A missing INI will be created with default settings when possible.
5. Launch Metro and load a main campaign save.

Install **only one** language variant. The German and English versions have the same DLL and INI filenames. To switch language, close Metro and replace only the tracker DLL with the desired edition; keep your INI.

The German development version was tested with Metro Reduxed FOV v1.2 for Last Light Redux; this English edition uses the same rendering and input code. Do not modify the FOV mod's files. Other mods and game builds have not been verified.

To uninstall, close Metro and remove only the tracker-installed DLL and INI (or restore your previous backed-up tracker DLL).

## Update 1.1.1

Fixes permanent binding to the initial swap chain, which could cause the HUD to disappear after the intro video. The overlay can reacquire a new surface, reinitialize on a device/window change and scale from actual back-buffer dimensions. A live test on the originally affected PC is still pending. Close Metro, replace only your tracker DLL and keep your INI.

## Controls

- **F9**: toggle the chapter-specific moral point objectives (hidden at startup).
- **F10**: toggle the entire HUD.
- In very small viewports, hold Ctrl + Up/Down to scroll if the complete objective list does not fit.

The tracker displays your live score, positive and negative points, the current chapter, the 110-point threshold, a good-ending forecast and a checklist of open, partial and completed objectives and negative events.

## Configuration

Open `MetroMoralTracker.ini` beside the game executable in a text editor:

```ini
[Hotkeys]
ToggleHints=F9
ToggleHUD=F10

[HUD]
Position=TopLeft
```

- `Position=TopLeft` = top left; `Position=TopRight` = top right. Applies to both HUD views.
- One key per action: F1-F24, A-Z, 0-9, Insert, Delete, Home, End, PageUp, PageDown, Numpad0-Numpad9, Esc, Tab, Enter, Backspace, Space, arrow keys, Pause or Numpad arithmetic keys. Key names are case-insensitive.
- Choose unused keys to avoid conflicts with the game, Steam, or other mods. The tracker does not consume game inputs.
- Invalid keys fall back to their defaults; identical effective bindings restore both default keys. Missing or invalid positions fall back to TopLeft.
- Restart the game after editing. Your existing settings are not overwritten on DLL updates.

## Compatibility and accuracy

Target game: the reported Epic Games Windows x64 build of Metro: Last Light Redux, main campaign, DirectX 11. The diagnostic confirmed the memory layout; in-game behavior is pending. Accepted `metro.exe` SHA-256:
`506e96bef28d0f8f64e682ae0a7d64d8c7164e367154fc5ad4c8cc02871b8cf7`.
Steam, GOG, other Epic executables, DLCs and DX12 rendering are not supported by this test build. The normal Steam release is unchanged. On an unknown executable name or hash, HUD hooks and memory reads remain inactive; DirectInput still forwards normally.

The 110-point threshold and 202 positive catalog points refer to the verified build. The forecast is an optimistic upper bound, **not a guarantee**: already missed opportunities in the current chapter may still be included, not every trigger has been individually confirmed, and future negative events can lower the final score. Provisional associations are explicitly marked. The tracker does not reveal objectives in future chapters. Unknown or inconsistent data do not produce a fabricated forecast.

The DLL is loaded as a DirectInput8 proxy and uses render hooks. It only reads moral and save-state data; it does not change the score or the ending. No network traffic, telemetry or tracker log files. The only file it may create is its INI. No game executable, assets or save files are distributed. The DLL is unsigned; do not disable security protections.

Source and QA: https://github.com/Koarria/Metro-Moral-Tracker/tree/test/ingame-epic-en-v1.1.4-test1/ingame (the source includes German QA notes and an English translation of all 150 task hints and five chapter notes). Both language builds use the same event catalog and numerical logic.

## Build from source

On Windows x64, install MSVC C++ desktop development tools, CMake and Git. From the `ingame` directory run `Build.bat EN` (Visual Studio 2026), which builds and tests the English DLL in `build-en\Release\`. The M02 GitHub Actions workflow builds and tests both HUD languages separately and creates ZIP artifacts with SHA-256 checksums; it does not publish a release or rebuild the external EXEs.

Third-party component licenses: Inter (SIL OFL 1.1), Dear ImGui v1.91.9b (MIT), MinHook v1.3.4 (BSD with third-party notices). Their full license texts accompany the DLL as comment lines in the packaged INI; only the DLL and INI are in the test ZIP. This is an unofficial fan-made mod and is not affiliated with the game developer or publisher.
