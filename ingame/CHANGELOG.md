# Ingame 1.1.4 – M02 security test candidate

- Release CFG and stack protection, pinned MinHook and ImGui commits, deterministic linking and an independent second build directory on the same runner. Verify PE and package before upload. No runtime source changes since M01.

- Independent DirectInput forwarding and game-only startup; validated executable name and SHA-256 before graphics initialization and memory reading.
- Renderer and DXGI hook discovery separated. Observe real factory/chain creation, with all three existing compatibility probes retained (legacy DX11, flip DX11 and DX12 method discovery).
- Preserve the DX11 surface selection, backend retry, render state and hotkey behavior from 1.1.3; task catalog, points, configuration and desktop/browser variants unchanged.
- Windows tests cover wrong executable identity, live factory/Present/Present1, resolution changes, and prior pixel/state-restoration regression cases.
- Candidate only: validate in the real game with FSR before publishing a release. A security scan is not a functional or security guarantee.

# Metro Moral Tracker – Ingame 1.1.3

**Ingame-only update / Nur Ingame-Mod (DE + EN).** The desktop and browser EXEs remain at v1.5.3 in the [joint release](https://github.com/Koarria/Metro-Moral-Tracker/releases/tag/v1.5.3).

## Facility – gameplay-confirmed corrections

- Correct conversation order: initial assault (trigger 2), locker conversation (3), follow the soldier and collect the weapon, electricians (1), and the guards' conversation (4).
- The first +2 no-kill sector bonus was observed at the exit through the hole in the cold storage room.
- Six task descriptions are now backed by the user's live gameplay observations; remaining uncertain mappings are still marked as such.
- Event IDs, point values, renderer, hotkeys and INI are unchanged.

## Facility – im Spiel bestätigte Korrekturen

- Gesprächsreihenfolge korrigiert: Misshandlung (Trigger 2), Waffenspind-Gespräch (3), Spindwaffe aufnehmen, Elektriker (1), Wachengespräch (4).
- Erster +2-Sektorbonus beim Verlassen des Kühlraums durch das Wandloch beobachtet.
- Sechs Aufgabenhinweise durch den Spieltest des Projektanwenders belegt; verbleibende Unsicherheiten bleiben gekennzeichnet.
- Keine Änderung an IDs, Punktwerten, Renderer, Hotkeys oder INI.

**Update:** Close Metro, download your language ZIP, replace only your own tracker `dinput8.dll` and keep your existing INI. Do not overwrite another mod's DLL.

**Aktualisieren:** Spiel schließen, Sprach-ZIP laden, nur die eigene Tracker-`dinput8.dll` ersetzen, vorhandene INI behalten. Keine fremde DLL überschreiben.
