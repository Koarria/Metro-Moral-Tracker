# Metro Moral Tracker – Ingame 1.1.6

- HUD uses Windows system fonts instead of embedded font data (fewer antivirus false positives).
- Unused Dear ImGui features disabled; version resource and PE checksum added.

- Das HUD nutzt Windows-Schriften statt eingebetteter Schriftdaten (weniger Antivirus-Fehlalarme).
- Ungenutzte ImGui-Funktionen abgeschaltet; Versionsinfos und PE-Prüfsumme ergänzt.

# Metro Moral Tracker – Ingame 1.1.4

**In-game only / Nur Ingame-Mod (DE + EN).** Desktop and browser executables remain at [v1.5.3](https://github.com/Koarria/Metro-Moral-Tracker/releases/tag/v1.5.3).

## Improvements

- Hardened native DLL builds: Control Flow Guard, stack protection, ASLR and DEP/NX; pinned MinHook and Dear ImGui dependency revisions.
- Independent second build directory on the same runner, byte-for-byte DLL comparison, PE security checks and archive verification now required in the regular CI pipeline.
- Separate DirectInput forwarding, game-only startup and verified executable identity before graphics initialization and moral-memory reading.
- Renderer and DXGI discovery separated, with all three existing compatibility paths preserved. The DX11 HUD, FSR recovery, task catalog, scoring, hotkeys and INI behavior remain intact.
- Both language builds passed the automated native tests and security checks. The user confirmed successful gameplay and repeated graphics settings changes with the M02 test candidate.

## Verbesserungen

- Erhöhte DLL-Build-Sicherheit: Control Flow Guard, Stack-Schutz, ASLR und DEP/NX; festgelegte MinHook- und ImGui-Commits.
- Zweiter Build im separaten Verzeichnis desselben Runners, DLL-Bytevergleich, PE-Sicherheitsprüfung und Archivprüfung künftig im regulären CI-Build verpflichtend.
- Getrennte DirectInput-Weiterleitung und Spielinitialisierung; Prüfung der EXE-Identität vor der Grafikinitialisierung und dem Auslesen der Moralpunkte.
- Render- und DXGI-Erkennung getrennt; alle drei Kompatibilitätspfade, der FSR-Fix und die bisherigen HUD-Funktionen, Aufgaben, Punkte, Tasten und INI-Einstellungen bleiben erhalten.
- Beide Sprachfassungen haben die automatisierten Tests und Sicherheitsprüfungen bestanden. Der Nutzer bestätigte den M02-Spieltest einschließlich mehrfacher Grafikeinstellungswechsel.

## Downloads and provenance / Downloads und Herkunft

These are the original M02 archives from [successful build 52556229442](https://github.com/Koarria/Metro-Moral-Tracker/actions/runs/52556229442), source commit `f95df42414fda6f4e01adaa8f1b2dec9bfa0eb4a`. The release preserves the tested DLL and archive bytes. Their bundled README still refers to M02; the repository documentation reflects the release. SHA-256 checksums, build provenance and both security reports are included as separate release assets. DLLs are unsigned; security checks do not guarantee absence of malware.

Dies sind die unveränderten M02-Archive des oben verlinkten Builds. Die mitgelieferten README-Dateien nennen daher noch M02. Die Repository-Dokumentation wurde aktualisiert. Prüfsummen, Build-Herkunft und Sicherheitsberichte liegen als separate Release-Dateien bei. Die DLLs sind nicht digital signiert; die Prüfungen sind keine Garantie für Schadsoftwarefreiheit.

**Update:** Close Metro, download your language ZIP, replace only your own tracker `dinput8.dll` and keep your existing INI. Do not overwrite another mod's DLL.

**Aktualisieren:** Spiel schließen, Sprach-ZIP laden, nur die eigene Tracker-`dinput8.dll` ersetzen, vorhandene INI behalten. Keine fremde DLL überschreiben.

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
