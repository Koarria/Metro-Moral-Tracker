# Metro Moral Tracker 1.5.0

## New: transparent OBS webcam counter

The existing Steam overlay EXE now offers a second lightweight web page designed for placement above a webcam in OBS Studio. The original full tracker remains available.

- Displays only the live signed moral total and ending threshold (e.g. 42 / 110), with optional German “Erhalten” label.
- Fully transparent background; customizable font color and size, optional black outline.
- Generate and copy the OBS URL directly from the overlay launcher. Design settings are stored in the URL (independent per OBS Browser source); no settings file or logs.
- The compact counter uses only derived score/threshold data, never chapter hints. Unavailable data displays a dash rather than a stale score.
- Existing Steam browser page, normal desktop tracker, and both native in-game language editions remain functionally unchanged from 1.4.1.

### OBS setup

Run `Metro_Moral_Tracker_Steam_Overlay.exe`. Select the desired style, click **OBS-URL kopieren**, and paste the URL into an OBS **Browser** source (suggested 640 × 128). Default URL: `http://127.0.0.1:8765/webcam`. Position the source above your webcam; increase source dimensions if necessary for larger fonts.

## Downloads (Windows x64)

All four standalone downloads in one release:

| File | Purpose |
| --- | --- |
| `Metro_Moral_Tracker.exe` | Desktop tracker (German) |
| `Metro_Moral_Tracker_Steam_Overlay.exe` | Steam browser overlay + new OBS webcam counter (German) |
| `Metro_Moral_Tracker_Ingame_DE.zip` | Native DirectX 11 in-game HUD (German) |
| `Metro_Moral_Tracker_Ingame_EN.zip` | Native DirectX 11 in-game HUD (English) |

The in-game HUD retains the 1.4.1 renderer transition fix. Install only one in-game language and retain custom INI settings. No tracker log files are created.

[English guide](https://github.com/Koarria/Metro-Moral-Tracker/blob/main/README.md) · [Deutsche Anleitung](https://github.com/Koarria/Metro-Moral-Tracker/blob/main/README.de.md)

All four downloads are built, tested and checksummed together. Previous releases are retained.
