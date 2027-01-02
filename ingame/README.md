# Metro Moral Tracker – Ingame v1.1.6 (Deutsch / Englisch)

Eigenständiges HUD für die Hauptkampagne von **Metro: Last Light Redux** (Windows x64, DirectX 11). Kein zweites Programm oder Steam-Browser erforderlich.

## Neu in 1.1.6

- Weniger Antivirus-Fehlalarme: Das HUD nutzt Windows-Schriften (Segoe UI, ersatzweise Arial/Tahoma) statt einer eingebetteten Schrift.
- Ungenutzte Funktionen der UI-Bibliothek abgeschaltet, Versionsinformationen ergänzt.

## Neu in 1.1.5

- Überarbeitete DirectInput-Weiterleitung mit Identitätsprüfung des Windows-Moduls und der Funktionszeiger. Rekursive Aufrufe werden begrenzt; bei Bedarf versucht der Tracker eine alternative, echte DirectInput8-Objekterzeugung.
- Verzögerte Initialisierung erst nach erfolgreichem äußerstem DirectInput-Aufruf und stabil erkanntem Spielfenster. Nur Present/Present1-Hooks; die drei Grafikerkennungspfade und die gemeinsame Hook-Aktivierung bleiben erhalten.
- Keine EXE-Dateihash-, Storefront-, PE-Header- oder Versionsprüfung. Der Name metro.exe bleibt als Schutz bei versehentlicher Installation in einer anderen Anwendung. Bestehende Laufzeitreferenz-, Zeiger-, Kapitel-, Ledger- und Stabilitätsprüfungen bleiben unverändert.
- Kein Diagnosecode in der veröffentlichten DLL, keine Diagnose-TXT und keine zusätzlichen Diagnoseabfragen.
- Unveränderte Moralpunktlogik, Aufgaben, HUD-Funktionen, deutschsprachige bzw. englischsprachige Texte und INI-Einstellungen.

Die zugrunde liegende Diagnoseversion Test 3 wurde erfolgreich im Spiel auf Steam und Epic getestet. Der Epic-Nutzer meldete zudem Erfolg mit seinen drei anderen Mods. Die neuen diagnosefreien Sprachpakete werden separat automatisiert geprüft. GOG ist noch nicht praktisch verifiziert; keine allgemeine Garantie für Drittanbieter-Mods.

## Installation

1. Spiel beenden.
2. **Nur eine** Sprachvariante herunterladen und entpacken.
3. dinput8.dll und MetroMoralTracker.ini neben metro.exe in den Spielordner kopieren. Eine bisherige eigene Tracker-DLL kann ersetzt werden; eine bereits angepasste INI behalten. Keine fremde dinput8.dll überschreiben.
4. Spiel starten und einen Spielstand laden.

Für einen Sprachwechsel bei geschlossenem Spiel nur die eigene DLL ersetzen. Zum Deinstallieren Spiel schließen und nur die vom Tracker installierte DLL und INI entfernen. Keine Windows-Systemdateien entfernen.

## Bedienung

- Live-Moralpunkte, positive und negative Ereignisse, aktuelles Kapitel, Schwelle 110 und Restpunkt-Prognose.
- F9: Aufgabenhinweise des aktuellen Kapitels ein-/ausblenden (beim Start verborgen).
- F10: Gesamtes HUD ein-/ausblenden.
- Bei kleinen Viewports mit überlanger Liste: Strg + Pfeil hoch/runter halten, um zu scrollen.

## Konfiguration

```ini
[Hotkeys]
ToggleHints=F9
ToggleHUD=F10

[HUD]
Position=TopLeft
```

Position=TopLeft oder TopRight (beide HUD-Ansichten). Je Funktion eine Taste: F1–F24, A–Z, 0–9, Insert, Delete, Home, End, PageUp, PageDown, Numpad0–Numpad9, Esc, Tab, Enter, Backspace, Space, Pfeiltasten, Pause oder Numpad-Rechenzeichen. Ungültige bzw. kollidierende Tasten verwenden die bisherigen Standardwerte. Änderungen erfordern einen Neustart. Freie Tasten wählen; die Mod blockiert keine Spieleingaben.

## Kompatibilität, Genauigkeit und Build

Nur Metro: Last Light Redux, Windows x64, Hauptkampagne, DirectX 11. Die DX12-Probe dient nur der Funktionserkennung. Bei nicht kompatiblen Laufzeitreferenzen werden nach maximal fünf Minuten keine HUD-Hooks installiert. Nicht in andere Anwendungen kopieren. GOG nicht getestet. Der Katalog und die optimistische Restpunkt-Prognose (keine Garantie) bleiben wie in 1.1.4; manche Ereigniszuordnungen sind vorläufig. Frühere Fixes zu Facility, Revolution und Render-Oberflächen bleiben erhalten.

Build: MSVC x64 Release mit METRO_SAFE_HOOK_STARTUP=ON, METRO_CRASH_DIAGNOSTIC=OFF und METRO_HUD_ENGLISH=OFF (DE) bzw. ON (EN). Für beide Sprachen werden native DirectInput- und DX11-Tests, Katalogparität, zwei unabhängige DLL-Builds, PE-Sicherheitsmerkmale und ZIP-Inhalt geprüft; Diagnosecode und feste EXE-Hashes werden im kompilierten Artefakt überprüft. Die ZIPs enthalten nur DLL und INI, einschließlich Lizenzhinweisen als INI-Kommentare. Unsigned DLL; Sicherheitsprogramme nicht abschalten.
