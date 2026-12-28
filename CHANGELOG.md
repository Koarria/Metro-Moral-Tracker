# Metro Moral Tracker 1.5.3

## OBS webcam – freely customizable text

- The fixed “Erhalten” checkbox is replaced by **Text davor** (text before the score) and **Text danach** (text after the score), each optional and up to 64 Unicode characters.
- Example: **Moral points: 42 / 110 for the good ending**. Both texts use the selected color, size and outline; the entire line automatically fits the OBS source.
- Existing OBS URLs, including `label=1` and `suffix=`, remain compatible. Copy the new URL into OBS to apply changes.

## Revolution – revised moral tasks (all four downloads)

- All six conversation hints now describe individual locations/dialogues, arranged in game-route order rather than internal ID order.
- Four mappings are supported by static level-script and guide comparison; two remain explicitly provisional. The secret's exact trigger requirements are still unresolved.
- Shared German / English catalogs are synchronized. No changes to event IDs, points, threshold, game-memory reading, renderer or hotkeys. No individual in-game verification of the new hints yet.

## Browser Overlay – renamed in 1.5.1

- The former `Metro_Moral_Tracker_Steam_Overlay.exe` is now `Metro_Moral_Tracker_Browser_Overlay.exe`. Its window and browser page use the new name.
- Open the full tracker in any local web browser at `http://127.0.0.1:8765/`; it can also be opened and pinned in Steam's in-game web browser (Shift + Tab).
- OBS users continue to use `http://127.0.0.1:8765/webcam`. Existing OBS source URLs and design parameters are unchanged.
- Close an older overlay instance before starting the renamed EXE. No duplicate legacy EXE in this release.

## OBS webcam counter (introduced in 1.5.0)

The Browser Overlay EXE now offers a second lightweight web page designed for placement above a webcam in OBS Studio. The original full tracker remains available.

- Displays the live signed moral total and ending threshold (e.g. 42 / 110), with independently customizable text before and after the score.
- Fully transparent background; customizable font color and size, optional black outline.
- Generate and copy the OBS URL directly from the overlay launcher. Design settings are stored in the URL (independent per OBS Browser source); no settings file or logs.
- The compact counter uses only derived score/threshold data, never chapter hints. Unavailable data displays a dash rather than a stale score.
- Existing Steam browser page, normal desktop tracker, and both native in-game language editions retain their existing behavior.

### OBS setup

Run `Metro_Moral_Tracker_Browser_Overlay.exe`. Select the desired style, click **OBS-URL kopieren**, and paste the URL into an OBS **Browser** source (suggested 640 × 128). Default URL: `http://127.0.0.1:8765/webcam`. Position the source above your webcam; increase source dimensions if necessary for larger fonts.

## Downloads (Windows x64)

All four standalone downloads in one release:

| File | Purpose |
| --- | --- |
| `Metro_Moral_Tracker.exe` | Desktop tracker (German) |
| `Metro_Moral_Tracker_Browser_Overlay.exe` | Full browser tracker, Steam in-game browser and OBS webcam counter (German) |
| `Metro_Moral_Tracker_Ingame_DE.zip` | Native DirectX 11 in-game HUD (German) |
| `Metro_Moral_Tracker_Ingame_EN.zip` | Native DirectX 11 in-game HUD (English) |

The in-game HUD retains the 1.4.1 renderer transition fix. Install only one in-game language and retain custom INI settings. No tracker log files are created.

[English guide](https://github.com/Koarria/Metro-Moral-Tracker/blob/main/README.md) · [Deutsche Anleitung](https://github.com/Koarria/Metro-Moral-Tracker/blob/main/README.de.md)

All four downloads are built, tested and checksummed together. Previous releases are retained.
