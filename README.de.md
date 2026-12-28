# Metro Moral Tracker – Anleitung

Ein eigenständiges Windows-Programm für die Hauptkampagne von **Metro: Last Light Redux**.

## Start

1. Unter [Releases](https://github.com/Koarria/Metro-Moral-Tracker/releases/latest) die Datei `Metro_Moral_Tracker.exe` herunterladen.
2. Die EXE starten. Kein Python, kein Installer, keine Kopie in den Spielordner nötig.
3. Das unterstützte Steam-Spiel starten und einen Spielstand der Hauptkampagne laden. Der Tracker findet den laufenden Prozess automatisch.

## Anzeige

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

Das Programm liest den Spielprozess ausschließlich; keine Speicheränderung, keine Code-Injektion, kein Netzverkehr im Betrieb, keine Änderungen an Spielständen. Der EXE ist Python bereits beigefügt. Sie ist nicht digital signiert; Schutzfunktionen nicht deaktivieren.

[Quellcode und Build-Anleitung](BUILD.md) · [Quellen und QA](QUELLEN_UND_QA.md)
