# Metro Moral Tracker – Ingame-Mod 1.1.4

**Neu in 1.1.4:** Control Flow Guard, feste Bibliotheksversionen per Commit und Vergleich zweier DLL-Builds. Getrennte Initialisierung und DXGI-Erkennung wie bei Exodus, mit unverändertem DX11-HUD und allen bisherigen FSR-Erkennungspfaden. Der praktische M02-Spieltest einschließlich mehrfacher Grafikeinstellungswechsel war erfolgreich. Der reguläre CI-Build prüft diese Sicherheitsmerkmale und die Übereinstimmung der DLLs aus zwei unabhängigen Build-Verzeichnissen vor jeder Veröffentlichung.

**Neu in 1.1.3:** sechs im Spiel bestätigte Facility-Hinweise, einschließlich der Gesprächsreihenfolge und des ersten +2-Lagerbonus am Ausgang des Kühlraums. Nur eigene Tracker-DLL ersetzen, bestehende INI behalten.

**Neu in 1.1.2:** überarbeitete Revolution-Hinweise in Spielreihenfolge; Punktwerte und HUD-Verhalten unverändert. Zwei Gesprächszuordnungen und der Geheimnistrigger sind weiterhin vorläufig.

Eigenständiges deutsches HUD für die Hauptkampagne von **Metro: Last Light Redux** (Windows x64, DirectX 11). Kein zweites Programm und kein Steam-Browser erforderlich. Die beiden externen Tracker bleiben separat nutzbar. Eine eigenständige [englische Fassung](README.en.md) steht ebenfalls als separater Download bereit.

## Installation

1. Spiel beenden.
2. `Metro_Moral_Tracker_Ingame_DE.zip` aus dem [separaten Ingame-Release v1.1.4](https://github.com/Koarria/Metro-Moral-Tracker/releases/tag/ingame-v1.1.4) herunterladen und entpacken.
3. `dinput8.dll` und `MetroMoralTracker.ini` neben `metro.exe` in den Spielordner kopieren. Eine zuvor installierte, eigene Tracker-DLL kann ersetzt werden (vorher sichern). **Eine fremde dinput8.dll nicht überschreiben**: andere Mods, die denselben DLL-Namen verwenden, sind nicht auf Kompatibilität geprüft.
4. Nur eine Sprachvariante installieren. Beide ZIPs verwenden dieselben Dateinamen. Für einen Sprachwechsel bei geschlossenem Spiel nur die eigene Tracker-DLL ersetzen. Eine bereits konfigurierte INI behalten. Fehlt sie, wird sie beim Spielstart nach Möglichkeit mit Standardwerten angelegt.
5. Metro starten und einen Spielstand laden.

Die Metro Reduxed FOV-Mod v1.2 für Last Light Redux wurde gemeinsam mit der Ingame-Mod erfolgreich getestet. Ihre Dateien bleiben unverändert. Andere Mods oder abweichende Spielversionen sind nicht verifiziert.

Zum Deinstallieren Spiel schließen und nur die vom Tracker installierte DLL und INI entfernen. Falls eine frühere eigene Tracker-DLL gesichert wurde, kann diese wiederhergestellt werden.

## Update 1.1.1

Korrigiert die dauerhafte Bindung an die erste Swap Chain, die beim Wechsel vom Intro zum Spiel zum Verschwinden des HUDs führen kann. Die Mod kann eine neue Render-Oberfläche übernehmen und das Backend bei Geräte- oder Fensterwechsel erneut initialisieren. Die Skalierung verwendet die tatsächliche Größe des Bildpuffers. Ein praktischer Test auf dem ursprünglich betroffenen System steht noch aus. Zum Update bei geschlossenem Spiel nur die eigene Tracker-DLL ersetzen; die INI behalten.

## Bedienung

- Live-Moralpunkte, positive und negative Ereignisse, aktuelles Kapitel, Schwelle 110 und Restpunkt-Prognose.
- **F9**: Aufgabenhinweise des aktuellen Kapitels ein-/ausblenden (beim Start verborgen). Die Liste zeigt offene, teilweise erfüllte und erledigte Aufgaben sowie negative Ereignisse.
- **F10**: Gesamtes HUD ein-/ausblenden.
- Bei sehr kleinen Viewports, wenn die Liste nicht hineinpasst: Strg + Pfeil hoch/runter halten, um zu scrollen.

## Konfiguration

`MetroMoralTracker.ini` im Spielordner mit einem Texteditor öffnen:

```ini
[Hotkeys]
ToggleHints=F9
ToggleHUD=F10

[HUD]
Position=TopLeft
```

- `Position=TopLeft` = links oben; `Position=TopRight` = rechts oben (beide HUD-Ansichten). Die Position bleibt bei wechselnder Größe am gewählten Rand verankert.
- Je Funktion eine Taste: F1–F24, A–Z, 0–9, Insert, Delete, Home, End, PageUp, PageDown, Numpad0–Numpad9, Esc, Tab, Enter, Backspace, Space, Pfeiltasten, Pause oder Numpad-Rechenzeichen. Groß-/Kleinschreibung ist egal. Die HUD-Beschriftung wird angepasst.
- Die Mod blockiert keine Spieleingaben. Freie Tasten wählen, um Konflikte mit Steam, dem Spiel und der FOV-Mod zu vermeiden.
- Ungültige Tasten verwenden den jeweiligen Standard; bei gleicher effektiver Belegung werden beide Standardtasten verwendet. Ungültige oder fehlende Position: links oben.
- Änderungen erfordern einen Neustart des Spiels. Neue DLL-Versionen überschreiben deine individuelle INI im Spielordner nicht.

## Kompatibilität und Genauigkeit

Unterstützt: der geprüfte Steam-x64-Build von Metro: Last Light Redux, Hauptkampagne, DirectX 11, SHA-256 der `metro.exe`:
`8b16746b2786ea3de533c8aec6fddb96de72633ef0b4234f6eb0eed1509adb31`.
Andere Builds (einschließlich GOG), DLCs und DX12-Darstellung sind nicht verifiziert; das HUD benötigt DX11. Bei einem unbekannten EXE-Namen oder -Hash bleiben HUD-Hooks und Speicherlesung inaktiv; DirectInput wird trotzdem weitergeleitet.

Die Schwelle 110 und die 202 positiven Katalogpunkte sind auf den verifizierten Build bezogen. Die Prognose ist eine optimistische Obergrenze, **keine Garantie**: bereits verpasste Möglichkeiten im laufenden Kapitel können enthalten sein, nicht alle Katalogauslöser sind einzeln bestätigt, zukünftige Minusereignisse können die Prognose senken. Hinweise auf spätere Kapitel werden nicht aufgedeckt. Bei inkonsistenten oder unbekannten Daten wird keine falsche Prognose angezeigt.

Die DLL wird vom Spiel als DirectInput8-Proxy geladen und leitet den ursprünglichen Export weiter. Sie nutzt Render-Hooks für das Overlay; die Moralpunkt- und Spielstanddaten werden ausschließlich gelesen, nicht verändert. Kein Netzwerk, keine Telemetrie, keine Tracker-Logdateien; die einzige von der Mod gegebenenfalls angelegte Datei ist die INI. Alte Logs der Entwicklungsstände können bei geschlossenem Spiel manuell entfernt werden. Keine Spiel-EXE, Speicherabbilder oder Spielstände werden mitgeliefert. Unsigned DLL: Schutzfunktionen nicht deaktivieren.

Quellen und Zuordnungsgrenzen: [QUELLEN_UND_QA.md](QUELLEN_UND_QA.md) (Achtung Spoiler; enthält auch die QA der externen Varianten).

## Lokaler Build

Windows MSVC x64 (VS Community 2026, C++-Desktopentwicklung), CMake, Git und Internet zum Abruf der gepinnten Bibliotheken erforderlich.
Im Verzeichnis `ingame` `Build.bat` (Deutsch) oder `Build.bat EN` (Englisch) starten. Die DLL und INI liegen anschließend unter `build\Release\` (DE) bzw. `build-en\Release\` (EN). CTest führt zehn Testprogramme aus, einschließlich echter DX11-WARP-Renderpuffer und Tests für Swap-Chain-Wechsel/erneute Initialisierung. Der M02-Testworkflow auf GitHub Actions baut und testet nur beide HUD-Sprachvarianten und erzeugt ZIP-Artefakte samt SHA-256-Prüfsummen. Er veröffentlicht kein Release.

Die M08-Entwicklungsversion wurde im Spiel einschließlich Moralpunktabgleich, Checkpoint-Neuladen, Kapitelwechsel, beiden Hotkeys, linker/rechter Ausrichtung und FOV-Mod bestätigt. Die Release-Bereinigung entfernt nur die Diagnose-Logging-Pfade; native Windows-Builds werden durch CI gebaut, der praktische Test der finalen DLL ist davon getrennt.

Die Font-Binärdaten sind eingebettet (Inter unter SIL OFL 1.1); Dear ImGui v1.91.9b und MinHook v1.3.4 behalten ihre MIT- bzw. BSD-Lizenz. Die ZIP enthält alle drei Lizenztexte. Quellcode-Nutzungsbedingungen wie im Hauptrepository. Inoffizielle Fan-Mod, nicht mit dem Entwickler oder Publisher verbunden.
