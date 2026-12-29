# Build and verification

The two standalone EXEs and both language editions of the native in-game DLL are published together. The public release is produced by [GitHub Actions](https://github.com/Koarria/Metro-Moral-Tracker/actions/workflows/build.yml) from the exact published source revision. The build uses a Windows x64 hosted runner, CPython 3.13.12 and the pinned PyPI toolchain in `requirements-build.txt`. There are no additional game files or proprietary build inputs.

## Inspect or rebuild locally

Use Windows x64 with official [CPython 3.13.12](https://www.python.org/downloads/) and Tkinter, and an Internet connection for fetching the build packages:

1. Download the source archive of the desired GitHub release or check out its tag.
2. Open PowerShell in the extracted project directory.
3. Run:

```powershell
python --version
python build_exe.py
```

Alternatively use `Build_EXE.cmd` with that Python version installed. The script creates an isolated venv, installs the pinned build dependencies from PyPI, runs unit tests and both GUI self-tests, packages two independent single-file x64 Windows GUI EXEs without UPX compression, checks both PE headers and runs each EXE with `--self-test`. GitHub Actions also executes browser-state tests using Node.js, plus a real headless Chromium/Edge test for transparent screenshot pixels. Publication requires success at each stage. The actual game is not required for these tests.

Output:
- `Fertig\Metro_Moral_Tracker.exe`
- `Fertig\Metro_Moral_Tracker_Browser_Overlay.exe`
- `Fertig\SHA256SUMS.txt` (one entry per EXE)

The overlay EXE bundles both Steam and transparent webcam HTML, CSS and JavaScript. The desktop EXE has no overlay web assets or web server entry point.

For source-only checks:
```powershell
python -m unittest discover -v
python live_tracker.py --self-test
python steam_overlay.py --self-test
node --test test_overlay_browser.js # optional, with Node.js installed
node --test test_webcam_chromium.js # Node 22+ and installed Edge/Chrome (or CHROMIUM_EXE)
```

The GUI self-test checks embedded data and measures task layout at all three target presets for all 30 chapters (90 combinations), and verifies that changing UI scale leaves the tracker state unchanged. The Browser Overlay self-test starts its local server on a temporary port, checks bundled full and webcam browser assets and requests derived sample data, spoiler status, webcam URL settings and clearing during a transition. The real browser test checks custom styles, literal Unicode prefixes and suffixes, live changes and transparent/unclipped text at 640 × 128 and after resizing. These tests do not replace live testing against a supported game installation.

## Native in-game DLL build

Use Windows x64, MSVC with C++ desktop workload, CMake and Git. From `ingame/`, run `Build.bat` for German or `Build.bat EN` for English (Visual Studio 2026) or configure using the installed MSVC generator:

```powershell
python ingame/verify_localization.py
cmake -S ingame -B ingame/build -A x64 -DMETRO_HUD_ENGLISH=OFF
cmake --build ingame/build --config Release
ctest --test-dir ingame/build -C Release --output-on-failure
python ingame/package_release.py --language DE
cmake -S ingame -B ingame/build-en -A x64 -DMETRO_HUD_ENGLISH=ON
cmake --build ingame/build-en --config Release
ctest --test-dir ingame/build-en -C Release --output-on-failure
python ingame/package_release.py --language EN
```

The native suite includes a portable selection/retry test and a real DirectX 11 WARP test using Dear ImGui, a test window and software-rendered swap chains. It verifies actual pixels, render-target restoration, 1440p transitions, resizing, backend recreation and retry after initialization failure. It does not depend on Metro or a physical GPU, and cannot reproduce every game-specific driver/hook combination. Live verification remains separate.

The packaging commands produce `ingame/dist/Metro_Moral_Tracker_Ingame_DE.zip` and `ingame/dist/Metro_Moral_Tracker_Ingame_EN.zip`, each with the tested language-specific DLL, INI, translated readme and three license texts. Packaging verifies the compiled DLL contains all 155 localized hint/note strings and none of the other language's. The joint release includes both ZIPs and both EXEs; all four are independently hashed and verified before publication.

## Verify the published downloads

Download the desired EXE and `SHA256SUMS.txt` from the same GitHub release. Compare:

```powershell
Get-FileHash .\Metro_Moral_Tracker.exe -Algorithm SHA256
# Or: Get-FileHash .\Metro_Moral_Tracker_Browser_Overlay.exe -Algorithm SHA256
Get-FileHash .\Metro_Moral_Tracker_Ingame_DE.zip -Algorithm SHA256
Get-FileHash .\Metro_Moral_Tracker_Ingame_EN.zip -Algorithm SHA256
Get-Content .\SHA256SUMS.txt
```

The hashes should match (case-insensitive). `BUILD_INFO.txt` identifies the source commit, workflow run and toolchain. Inspect that run's logs for the build and self-tests. Check out the corresponding tag to review and independently rebuild the code. A rebuild need not be byte-for-byte identical because Windows packaging and runner environments can differ.

## Future releases (maintainer)

Update `VERSION` and `CHANGELOG.md` together with the code; push to `main`. GitHub Actions builds and tests every pushed revision and creates a new release/tag only if that version does not already exist. Existing releases are never replaced. Pull requests are tested but do not publish. If a release build fails, fix the cause and rerun before publishing. Build artifacts are retained for 30 days; published release assets are separate.

For a native-only hotfix, increment only `ingame/VERSION` (and the corresponding CMake version and in-game changelog); keep the root `VERSION` unchanged. The push then runs only the two native Windows builds and publishes `ingame-vX.Y.Z` with both ZIPs, not the EXEs. The latest full-release link continues to point to the combined release. A manual workflow dispatch can select full or ingame mode.
