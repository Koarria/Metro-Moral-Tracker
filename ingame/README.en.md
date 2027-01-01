# Metro Moral Tracker – Ingame 1.1.4 Crash Diagnostic EN Test 2

**Temporary diagnostic candidate. Steam testing first; actual Epic compatibility remains unverified.** Based on Crash Diagnostic Test 1 (eba6668404855c4b52628a5d8e2fcbce932b1719). Test 1's report stopped at the first factory-hook activation during the original DirectInput initialization. The last checkpoint is not conclusive proof of cause.

## What changed

- Runtime startup is scheduled only after a successful original DirectInput8Create call. The same live-reference guard and a stable, visible, sufficiently sized own-process window are required for at least one second. A five-minute readiness timeout leaves hooks uninstalled.
- The diagnostic build omits global DXGI factory and swap-chain-creation hooks. All three original discovery probes (DX11 legacy, DX11 flip, DX12) remain. Only executable image-backed Present/Present1 targets are prepared; references to their modules remain held to prevent unloading.
- All discovered methods are queued with MinHook and activated once, after probe objects and the hidden probe window have been released. A reported activation failure leaves drawing disabled; potentially active detours retain their original-call trampolines. No retries or forced exception recovery.
- More startup and hook checkpoints, plus bounded status snapshots after 5, 15, 30 and 60 seconds of successful startup. No changes to tracker scoring, catalog, memory layout, F9/F10, rendering code or configuration. DX11 main-campaign HUD only. DX12 is discovery only.
- No fixed game executable hash; no attempt to support arbitrary third-party mod combinations.

## Test

Close Metro and temporarily disable other mods. Copy the diagnostic DLL next to metro.exe, replacing only the existing Moral Tracker DLL. Keep the existing tracker INI or use the supplied one. Launch Metro once, load a main campaign checkpoint if possible, test the HUD and F9/F10, and exit. After a successful run or crash, copy the contents of **MetroMoralTracker-Diagnostic.txt** from the game directory (fallback: %TEMP%). If no fresh report exists, report that. No Windows crash report is requested.

The report replaces the previous session when the DirectInput export is first called. Nothing is logged inside DllMain. Fixed labels, API status codes, relative milliseconds, thread IDs and fixed module categories only; no paths, raw addresses, account data, chapter names, scores, save content, executable bytes or memory dumps. No network transmission. Checkpoints are immediately flushed and bounded. The last record is not proof of cause. An early loader failure or report-writing failure may leave no new report.

## Verification

Configure Windows MSVC x64 Release with -DMETRO_HUD_ENGLISH=ON -DMETRO_CRASH_DIAGNOSTIC=ON. The safe startup path and logging are diagnostic-only on this branch. Automated tests include visible-window readiness, real DX11 WARP probe discovery and deferred activation, original-call forwarding, legacy/flip/resize transitions, and durable concurrent logging. Independent clean build comparison and PE hardening/package verification are required before the separate prerelease is published. Only DLL and INI are packaged, including license notices as INI comments.

The diagnostic is not intended for routine gameplay. MinHook's batch activation still suspends threads; even with the reduced hook set and delayed startup a crash is possible. Probe-only discovery could miss an implementation unique to the actual game's graphics configuration. Actual Steam and Epic tests are needed. Do not disable security protections.
