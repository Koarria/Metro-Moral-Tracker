# Metro Moral Tracker 1.2.0

## Choose one of two standalone Windows executables

- **Metro_Moral_Tracker.exe** – unchanged desktop tracker for a second monitor; no web server.
- **Metro_Moral_Tracker_Steam_Overlay.exe** – independent tracker for the pinned Steam overlay browser. Includes its own local web server at http://127.0.0.1:8765/, live moral points, automatic chapter detection, optimistic forecast and optional current-chapter moral tasks.
- Both single-file EXEs bundle Python. No additional installation or modifications to the game.
- Overlay spoilers start hidden, with completed and negative tasks marked by color. Choose automatic hiding or showing on chapter changes.
- The overlay web server listens on the local PC only; no external connections, raw memory exports or Steam/game injection.
- GitHub Actions builds, tests and publishes both files with SHA-256 checksums. The Steam browser prototype was successfully tested in-game; the integrated variant still needs live-game verification.

See README.md / README.de.md for setup.
