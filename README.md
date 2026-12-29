# Metro Moral Tracker

A desktop, browser overlay or native in-game HUD companion for **Metro: Last Light Redux** on Windows. Track your moral points during the main campaign, see the current chapter's progress, and optionally reveal its moral-event checklist.

**[Download the latest Windows release](https://github.com/Koarria/Metro-Moral-Tracker/releases/latest)** · [Deutsche Anleitung](README.de.md) · [Build from source](BUILD.md)

[![Windows build](https://github.com/Koarria/Metro-Moral-Tracker/actions/workflows/build.yml/badge.svg)](https://github.com/Koarria/Metro-Moral-Tracker/actions/workflows/build.yml)

## Features

- Live signed moral point total, positive and negative points, and the 110-point threshold.
- Automatic chapter recognition with English / German chapter names; manual selection as a fallback.
- Chapter progress: points earned, catalog maximum, penalties and remaining optimistic points.
- Optional spoiler checklist for the current chapter, with visual status for collected or negative events. Hidden at startup; choose whether to reveal or hide it on chapter changes.
- Event details, chapter overview and always-on-top desktop mode. These are desktop-only features.
- UI scaling presets: 1080p (100%), 1440p (133%), 2160p (200%) — in the desktop EXE.
- Separate Browser Overlay EXE with live points, automatic chapter recognition, forecast and optional chapter tasks. No code injection.
- OBS webcam counter: transparent text only, with customizable text color, size, custom prefix and suffix text, and outline.

## Choose one of four Windows downloads

| Download | Intended use | Local web server |
| --- | --- | --- |
| `Metro_Moral_Tracker.exe` | Desktop / second monitor, all desktop features | No |
| `Metro_Moral_Tracker_Browser_Overlay.exe` | Web browser, pinned Steam in-game browser, or transparent OBS webcam counter | Yes, loopback only |
| `Metro_Moral_Tracker_Ingame_DE.zip` | Native DirectX 11 HUD (German) | No |
| `Metro_Moral_Tracker_Ingame_EN.zip` | Native DirectX 11 HUD (English) | No |

Both EXEs are standalone x64 Windows programs with Python bundled, requiring no game-directory installation. Each separate in-game ZIP contains the DLL, INI, instructions and licenses. **Current in-game release:** [v1.1.4 (DE / EN)](https://github.com/Koarria/Metro-Moral-Tracker/releases/tag/ingame-v1.1.4) includes strengthened build security and preserves the FSR fix. The standalone EXEs remain at v1.5.3 in the joint release.

### Native in-game HUD

Close Metro and extract either `Metro_Moral_Tracker_Ingame_DE.zip` or `Metro_Moral_Tracker_Ingame_EN.zip`. Install one language only: both archives use the same DLL and INI filenames. Copy `dinput8.dll` and `MetroMoralTracker.ini` next to `metro.exe`, preserving your existing personal tracker INI and never overwriting another mod's DLL. Start the game. **F9** toggles the optional task checklist; **F10** toggles the entire HUD. Both keys and top-left/top-right placement are configurable. The native HUD is available in separate German and fully English editions and draws directly in the DX11 game, without the Steam browser, a separate EXE or tracker logs. The German edition was tested with the FOV mod v1.2; both language builds share the same render and input code. Other mods are not verified.

[English in-game documentation](ingame/README.en.md) · [Deutsche Ingame-Anleitung](ingame/README.md).

### Desktop

1. Download `Metro_Moral_Tracker.exe` from **Releases**. No separate Python or installation into the game directory is required.
2. Run the EXE and start Metro: Last Light Redux (or run the tracker while the game is already running).
3. Load a main campaign save or start a new campaign. The tracker detects the supported game process automatically.
4. Use **Oberfläche** to select the interface size. The preset applies immediately; 1080p is the startup default. The scaling multiplier is relative to the original interface and does not change Windows display settings.
5. Use **Spoiler anzeigen** to reveal the current chapter's tasks, if desired. **Spoiler bei Kapitelwechsel** controls default visibility on chapter changes.

### Browser Overlay (regular browser or Steam in-game browser)

1. Close any running older overlay EXE or test server. Start `Metro_Moral_Tracker_Browser_Overlay.exe`; leave its small launcher running (minimizing it is fine).
2. Start Metro and load the main campaign. Open `http://127.0.0.1:8765/` (copy it from the launcher's **BROWSER-OVERLAY** section) in a regular web browser on the same PC. The Steam overlay is not required for this view.
3. **Optional – use inside Steam:** In-game, press **Shift + Tab** (the default Steam overlay shortcut). Open the Steam overlay's web browser, enter the same URL, and pin the browser window. Adjust its size and opacity in the Steam overlay, then close the overlay to continue playing.
4. To change spoiler visibility, click **Spoiler anzeigen / ausblenden** on the tracker page. The dropdown controls whether tasks are automatically shown on chapter changes. Tasks start hidden when the page loads. Completed, partial and negative tasks are marked by color; expand the window for longer lists.
5. The page continuously updates while the EXE is running. Close the launcher when finished; the local web server stops with it.

The port 8765 must be available. The Steam overlay must be enabled only if using its in-game browser. The Browser Overlay does not include the desktop's manual chapter selector, event/chapter overview or UI scaling presets; it uses automatic chapter detection and a responsive layout. The pinned-browser approach was confirmed in exclusive fullscreen with a prototype; the integrated version still needs a live-game test.

### OBS webcam counter

1. Run the latest `Metro_Moral_Tracker_Browser_Overlay.exe` and leave it running.
2. In **OBS-WEBCAM**, choose text color (**Schriftfarbe**), text size (16–160 px), optional black outline (**Schwarze Kontur**), and your own text before (**Text davor**) and after (**Text danach**) the score (up to 64 characters each).
3. Click **OBS-URL kopieren**, or use `http://127.0.0.1:8765/webcam` for the defaults.
4. In OBS add a **Browser** source. Paste the URL, disable Local file, set a starting width of **640** and height of **128**, and place/scale the source above your webcam. Increase source dimensions if necessary for larger type. No custom CSS required. When changing the design, paste the newly generated URL into OBS.

The webcam source displays the live signed moral total (points gained minus points lost) and the 110-point threshold: **42 / 110**. For example, enter `Moral points:` in **Text davor** and `for the good ending` in **Text danach** to show **Moral points: 42 / 110 for the good ending**. Either field can be left empty. Both share the selected color and outline; custom text is automatically scaled down to fit on one line. Existing OBS URLs with `label=1` still display the old German label. The background is fully transparent; no spoilers, controls or panels are rendered. If live data are unavailable, the source shows **— / 110** instead of stale data. The URL keeps each OBS source's style independently, so the design remains stored in OBS. The full browser page and webcam counter can run simultaneously from the same EXE/server on the same PC. No additional program or game modification required.

The two external EXEs have a German interface and German task hints; the native in-game HUD is available in both German and English. Windows 11 x64 and the following Steam build are supported. Other releases, DLCs and game versions are not verified.

## Compatibility and accuracy

The supported `metro.exe` SHA-256 is:

`8b16746b2786ea3de533c8aec6fddb96de72633ef0b4234f6eb0eed1509adb31`

The ending threshold of **110** was derived from the verified game's ending check. Positive opportunities in the main campaign catalog total 202 points across 30 chapters, 150 distinct IDs and 151 script instances; this does not prove that every opportunity can be collected in one playthrough. Some task descriptions are inferred from published guides and internal identifiers, and their exact triggers have not all been independently playtested. The displayed forecast is an optimistic upper bound, not a guarantee of the ending. See [sources and QA](QUELLEN_UND_QA.md).

## Privacy and security

The two EXE variants run externally, request only process query/read rights (`0x0410`), and use Windows read-only process APIs. They do not write game memory, inject code or alter saves. The desktop EXE does not use the network at runtime. The Browser Overlay EXE hosts its own page and derived tracker state at `127.0.0.1:8765` only; no LAN listener, external network requests, telemetry or raw game-memory dumps. The local page is not password-protected and is accessible to other applications on the same PC. No Steam account credentials are requested. It does not create tracker log files or persist spoiler/UI scaling preferences. The single-file Windows EXE temporarily extracts its bundled Python runtime. It is not digitally signed; do not disable security protections to run it.

The in-game option is a DirectInput8 proxy DLL loaded by the game and uses render hooks; the moral data are read-only, with no save modification, network traffic, telemetry or tracker log files. It only creates its INI if missing. The DLL is unsigned.

The release is built automatically on GitHub Actions, with automated tests, frozen-EXE self-tests for the two EXE variants, C++ tests for both language builds of the DLL, SHA-256 and source revision information. Verification instructions are in [BUILD.md](BUILD.md).

## Source availability

The source is publicly visible for inspection and local build verification. No general open-source license or permission for redistribution/modification of this project's code is granted at present. The packaged application may be downloaded and used. Third-party components retain their own licenses; see [third-party notices](THIRD_PARTY_NOTICES.md).

Unofficial fan-made companion; not affiliated with the game developers or publishers.
