# Metro Moral Tracker – Anleitung

Vier eigenständige Windows-Downloads für die Hauptkampagne von **Metro: Last Light Redux**.

## Download: eine der vier Varianten auswählen

| Datei | Verwendung | Lokaler Webserver |
| --- | --- | --- |
| `Metro_Moral_Tracker.exe` | Normaler Tracker, z. B. auf dem zweiten Monitor | Nein |
| `Metro_Moral_Tracker_Browser_Overlay.exe` | Webbrowser, angehefteter Steam-Ingame-Browser oder transparente OBS-Webcam-Anzeige | Ja, nur auf diesem PC |
| `Metro_Moral_Tracker_Ingame_DE.zip` | Native DirectX-11-Ingame-Mod (Deutsch) | Nein |
| `Metro_Moral_Tracker_Ingame_EN.zip` | Native DirectX-11-Ingame-Mod (Englisch) | Nein |

Beide EXEs enthalten Python. Die Ingame-Mod benötigt keine EXE. Alle vier Downloads befinden sich im gemeinsamen [Release](https://github.com/Koarria/Metro-Moral-Tracker/releases/latest). **Aktueller Ingame-Hotfix:** [v1.1.3 (DE / EN)](https://github.com/Koarria/Metro-Moral-Tracker/releases/tag/ingame-v1.1.3) korrigiert die Facility-Hinweise. Die EXEs bleiben v1.5.3.

## Start – native Ingame-Mod

1. Spiel schließen, die gewünschte Sprachfassung (`Metro_Moral_Tracker_Ingame_DE.zip` oder `Metro_Moral_Tracker_Ingame_EN.zip`) herunterladen und entpacken. Nur eine der beiden Sprachfassungen installieren.
2. `dinput8.dll` und `MetroMoralTracker.ini` neben `metro.exe` kopieren. Eine vorhandene eigene Tracker-INI behalten; keine fremde dinput8.dll überschreiben.
3. Starten. **F9** zeigt die Kapitelaufgaben; **F10** schaltet das HUD um. Hotkeys und Position (links/rechts oben) sind in der INI frei wählbar.

Die deutsche Fassung wurde mit der FOV-Mod v1.2 gemeinsam getestet. Beide Sprachfassungen nutzen dieselbe Renderer- und Eingabelogik. Kein externer Tracker, keine Logdateien. [Ausführliche deutsche Anleitung](ingame/README.md) · [English instructions](ingame/README.en.md).

## Start – normaler Tracker

1. Unter [Releases](https://github.com/Koarria/Metro-Moral-Tracker/releases/latest) die Datei `Metro_Moral_Tracker.exe` herunterladen.
2. Die EXE starten. Kein Python, kein Installer, keine Kopie in den Spielordner nötig.
3. Das unterstützte Steam-Spiel starten und einen Spielstand der Hauptkampagne laden. Der Tracker findet den laufenden Prozess automatisch.

## Start – Browser Overlay (Webbrowser oder Steam-Ingame-Browser)

1. Einen ggf. laufenden früheren Overlay-Server bzw. die alte EXE beenden und `Metro_Moral_Tracker_Browser_Overlay.exe` starten. Das kleine Startfenster geöffnet lassen oder minimieren.
2. Metro starten und einen Spielstand laden. Die Adresse `http://127.0.0.1:8765/` im Abschnitt **BROWSER-OVERLAY** kopieren und in einem normalen Webbrowser auf demselben PC öffnen. Das Steam-Overlay wird dafür nicht benötigt.
3. **Optional – direkt im Spiel über Steam:** **Umschalt + Tab** öffnet standardmäßig das Steam-Overlay. Dort den Webbrowser öffnen, dieselbe Adresse eingeben und das Browserfenster anheften. Größe und Deckkraft im Steam-Overlay einstellen und das Steam-Overlay schließen.
4. Der Punktestand aktualisiert sich weiter. Für die Spoiler-Aufgaben **Spoiler anzeigen / ausblenden** anklicken. Die Aufgaben werden bei Kapitelwechsel standardmäßig verborgen; optional **Anzeigen** auswählen. Beim Neuladen sind sie wieder standardmäßig verborgen. Erledigte, teilweise erledigte und negative Ereignisse sind farblich gekennzeichnet.
5. Zum Beenden das Startfenster schließen; der lokale Server wird beendet.

Port 8765 muss frei sein. Nur bei Nutzung des Steam-Ingame-Browsers muss das Steam-Overlay aktiviert sein. Diese Variante nutzt automatische Kapitelerkennung und ein responsives Browserlayout (keine manuelle Kapitelauswahl, Ereignis-/Kapitelübersicht oder Desktop-Skalierungsoptionen). Der angeheftete Steam-Browser wurde mit dem Prototyp im exklusiven Vollbild erfolgreich getestet; der integrierte Tracker benötigt noch einen Live-Spieltest.

## OBS – kompakter Webcam-Zähler

1. Die aktuelle `Metro_Moral_Tracker_Browser_Overlay.exe` starten und geöffnet lassen.
2. Unter **OBS-WEBCAM** Schriftfarbe, Schriftgröße (16–160 px), die schwarze Kontur und **Text davor** sowie **Text danach** (je bis zu 64 Zeichen) einstellen.
3. **OBS-URL kopieren** anklicken. Ohne Anpassung geht auch `http://127.0.0.1:8765/webcam`.
4. In OBS Studio eine **Browser-Quelle** hinzufügen, die kopierte URL einfügen und als Ausgangsgröße **640 × 128** einstellen. „Lokale Datei“ muss deaktiviert sein; kein eigenes CSS nötig.
5. Die Quelle über der Webcam platzieren und in der Szene positionieren bzw. skalieren. Bei einer größeren Schrift ggf. die Browser-Quellengröße erhöhen. Nach einer Designänderung die neu kopierte URL in OBS einfügen.

Beispiel: In **Text davor** `Erhalten:` und in **Text danach** `für das gute Ende` eintragen. Anzeige: **Erhalten: 42 / 110 für das gute Ende**. Beide Felder sind unabhängig, können leer bleiben und werden bei Bedarf automatisch verkleinert. Alte OBS-URLs mit `label=1` behalten das bisherige „Erhalten“.

Die Ansicht zeigt den live aktualisierten Nettopunktestand (erhaltene minus verlorene Punkte), die Endingschwelle und auf Wunsch eigene Texte davor und danach. Kein Hintergrund, keine weiteren Daten oder Spoiler; die schwarze Textkontur ist abschaltbar. Ohne aktuelle Spieldaten wird **— / 110** statt eines alten oder falschen Punktestands angezeigt. Die URL speichert das Design unabhängig je Browser-Quelle in OBS, nicht in der EXE. Die vollständige Browser-Ansicht unter `http://127.0.0.1:8765/` bleibt unverändert. Beide Ansichten können gleichzeitig geöffnet sein und verwenden denselben lokalen Tracker. Kein zusätzlicher Download oder separater Server nötig; funktioniert auf demselben PC wie die EXE.

## Anzeige – normaler Tracker

- Gesamtpunktestand / Schwelle 110, erhaltene und verlorene Punkte.
- Automatisch erkanntes Kapitel (englischer und deutscher Name), erspielte Kapitelpunkte und mögliche Restpunkte.
- **Ereignisse** zeigt die gebuchten internen Ereignisse, **Kapitel** die Kapitelübersicht.
- **Immer oben** hält das Desktop-Fenster im Vordergrund; kein In-Game-Overlay.
- **Spoiler anzeigen** öffnet die aktuelle Kapitel-Checkliste. Grün: positive Buchung; grau: noch nicht gebucht (möglicherweise bereits verpasst); gelb: negatives Ereignis bisher vermieden bzw. teilweise erfülltes Mehrfachereignis; rot: negativer Wert gebucht. ≈ / ?: Zuordnung oder genauer Auslöser unsicher.

### Oberfläche

Über das Dropdown **Oberfläche** die gewünschte Größe auswählen: 1080p (100 %), 1440p (133 %) oder 2160p (200 %). Schrift, Abstände und Tabellen sowie die Moral-Aufgaben werden sofort angepasst, ohne Spielstand oder Spoiler-Zustand zu ändern. 1080p ist nach jedem Neustart voreingestellt. Keine Einstellungsdatei, kein Registry-Eintrag. Die Skalierung ist relativ zur bisherigen Oberfläche und verändert die Windows-Anzeigeeinstellungen nicht. Bei sehr hoher Windows-DPI-Skalierung kann auf einem Monitor weniger Platz für die Aufgaben bleiben.

### Spoiler bei Kapitelwechsel

- **Ausblenden** (Standard nach jedem Neustart): Hinweise nach Kapitelwechsel verborgen; manuell öffnen.
- **Anzeigen**: Hinweise bei jedem Kapitelwechsel automatisch offen; manuell für das aktuelle Kapitel ausblenden.

Die Auswahl gilt nur für die laufende Sitzung. Das Programm speichert keine Einstellung. Die Liste nutzt eine bis drei Spalten ohne Scrollleiste; bei sehr kleinen Arbeitsflächen oder sehr hoher Anzeige-Skalierung kann die gleichzeitige Sichtbarkeit eingeschränkt sein.

## Einschränkungen

Unterstützt: Windows 11 x64, Hauptkampagne, verifizierter Steam-Build. Die Schwelle 110 wurde aus der Endprüfung des unterstützten Spiels ermittelt. Die Restprognose ist eine optimistische Obergrenze; bereits verpasste Aufgaben und zukünftige Minuspunkte können sie verringern. Nicht jede Guide-Zuordnung ist einzeln im Spiel bestätigt.

Die beiden externen EXEs lesen den Spielprozess ausschließlich; keine Speicheränderung, keine Code-Injektion, keine Änderungen an Spielständen. Die Ingame-Mod wird dagegen als Proxy-DLL geladen und nutzt Render-Hooks; moralische Daten und Spielstände liest sie nur, ohne Netzwerk oder Logdateien. Der normale Tracker nutzt keinen Netzverkehr. Die Overlay-Variante stellt ausschließlich auf `127.0.0.1:8765` eine lokale Webseite mit abgeleiteten Tracker-Daten bereit (kein LAN-Zugriff, keine externen Anfragen, keine Telemetrie, keine Rohspeicherberichte). Die Seite ist ohne Passwort für andere Programme auf demselben PC erreichbar. Steam-Zugangsdaten werden nicht benötigt. Der EXE ist Python bereits beigefügt. Sie ist nicht digital signiert; Schutzfunktionen nicht deaktivieren.

[Quellcode und Build-Anleitung](BUILD.md) · [Quellen und QA](QUELLEN_UND_QA.md)
