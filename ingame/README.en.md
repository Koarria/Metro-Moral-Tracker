# Metro Moral Tracker – Ingame 1.1.4 Crash Diagnostic EN Test 1

**Temporary diagnostic build, not a regular release.** Based on Universal Test 1 (commit a0cb718fe4fead0c2b9c0201735c808efe79127e), with explicit checkpoint logging added. The same memory validation, graphics discovery and three fallback probes, overlay, scoring and chapter catalog are retained. No fixed executable hash. No repair or special support for third-party mods is attempted here.

## Test instructions

1. Close Metro completely. Temporarily remove other mods' loader DLLs from the game directory (if installed). Do not remove original game files or overwrite another mod's dinput8.dll.
2. Back up your previous Moral Tracker DLL. Download the diagnostic ZIP and copy its dinput8.dll next to metro.exe. Keep your existing tracker INI, or use the supplied INI if none exists.
3. Before retrying, keep any old diagnostic report elsewhere. Start the game and, if possible, load a main campaign checkpoint and test F9 and F10.
4. After the game closes or crashes, open **MetroMoralTracker-Diagnostic.txt** in the game folder. If it is not there, check the Windows temporary folder (type %TEMP% in File Explorer).
5. Copy the text for the mod developer. If no fresh report was created, note whether the crash was immediate and provide the faulting module and exception code from the Windows Application error report, if available.
6. Restore your backed-up normal tracker DLL when finished. Do not use the diagnostic for routine gameplay.

The report is replaced at the first DirectInput export call in each new game process. It starts outside DllMain to avoid I/O under the Windows loader lock. A crash before that point or failure to open/write a report may leave no new report. Logs contain fixed stage labels, selected API return codes, elapsed time, sequence numbers, thread IDs and presence/location categories of a few fixed module names. No absolute paths, account data, save data, chapter names, scores, raw memory addresses, executable bytes or memory dumps. No network or log uploads. Review the report before sharing. All lines are flushed; repeated stages and overall output are bounded. The last logged operation is a clue, not definitive proof, since game threads run concurrently and diagnostic I/O can change timing.

## Build and verification

Windows MSVC x64 Release: configure with -DMETRO_HUD_ENGLISH=ON -DMETRO_CRASH_DIAGNOSTIC=ON. With the diagnostic option off the logging code is not compiled into the DLL. GitHub Actions performs the usual automated tests and a logger test with forced termination of a separate test child, reproduces the DLL in a second clean directory, verifies hardening and packs only DLL and INI (license notices appended as comments). No original release is replaced.

The same F9/F10 controls and INI settings as the standard tracker apply. DirectX 11 main campaign only. The DX12 probe is for graphics-hook discovery, not a DX12 HUD. This build requires a practical Steam/Epic test; passing automated tests does not establish storefront or mod compatibility. Unsigned DLL. Do not disable your security protections.
