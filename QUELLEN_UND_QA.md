# Moral-Aufgaben: Herkunft und Prüfstatus

Stand: 28.12.2026, öffentliche Version 1.2.0 auf Basis der getesteten 1.0.0 / P22. Die Hinweise enthalten Kapitel-Spoiler.

## Spielinterne Basis

- Grundlage: Kapitelkatalog, ermittelt aus verknüpften
  Spielskriptinstanzen des geprüften Steam-Builds.
- 30 Hauptspielkapitel, 150 unterschiedliche Ereignis-IDs,
  151 Skriptinstanzen (+202 als Summe positiver Vergaben,
  -108 als Summe negativer Vergaben).
- Die Punktwerte stammen aus dem Katalog, nicht aus Guides.
- Die Statusmarkierung basiert auf den tatsächlich gespeicherten
  (Ereignis-ID, signed point value)-Paaren und ihrer Häufigkeit.
- Zwei Instanzen einer identischen ID sind als 0/2, 1/2, 2/2
  zusammengefasst. Eine individuelle Ortszuordnung ist nicht möglich.
- Die Katalogsumme ist kein bewiesener maximaler Netto-Endstand.

## Quellen für die deutschen Hinweise

Die Formulierungen sind eigene, auf das Nachschlagen am jeweiligen
Spielabschnitt ausgerichtete Zusammenfassungen. Die internen IDs,
Punkte und Guide-Beschreibung werden getrennt verwaltet.
Primäre Guide-Abgleiche:

- A: Steam-Guide „100% Achievement Guide: Metro 2034 - Last Light:
  Redux“ (Redux-spezifisch), https://steamcommunity.com/sharedfiles/filedetails/?id=2033069986
- B: Steam-Guide „Metro Last Light Moral Points“, BLERGH
  (älter, mögliche Abweichungen zwischen Original und Redux),
  https://steamcommunity.com/sharedfiles/filedetails/?id=364665025
  (alternativ archivierte Darstellung https://steamsolo.com/guide/metro-last-light-moral-points-metro-last-light-redux/)
- H: HubPages, „How to Get the Good Ending in Metro: Last Light“,
  https://discover.hubpages.com/games-hobbies/How-To-Get-The-Good-Ending-In-Metro-Last-Light
- O: eigene Spielstand-Messungen; diese bestätigen konkrete
  gebuchte IDs und teilweise den Ereignismoment.
- ID: nur aus der internen Bezeichnung erschlossen; exakte
  Auslösebedingung noch nicht in zugänglichen Guides gefunden.

Die Beschreibungen sind je Zeile mit Quellenkürzeln und einem
Qualitätswert in moral_hints.json gepflegt. Vor v1.5.3 hatten 109 IDs eine
plausible direkte Entsprechung (beschreibende ID und Guide),
35 waren mit „≈“ markiert (vorläufige Zuordnung oder unsicherer Detail-
Trigger), 6 mit „?“ (nur interne ID, Ort/Bedingung nicht bestätigt).
„guide“ bedeutet Übereinstimmung der Beschreibung mit der Quelle,
nicht verifizierter Einzelspieltest. Ältere Guides können zusätzliche
oder fehlende Ereignisse erwähnen; diese werden nicht einfach in den
internen Katalog übernommen. Bei widersprüchlichen Informationen
wurde der Hinweis qualifiziert.

## Prüfung

- 82 automatisierte Python-Tests für Kernfunktionen, Skalierung und Overlay; zusätzlich fünf JavaScript-Tests zur Spoiler-Sichtbarkeit.
- Vollständige 1:1-Abdeckung der 150 internen IDs, alle 30 Kapitel.
- Doppelte Buchung, Teilfortschritt, falscher Punktwert, Minusereignis,
  Save-Rollback, unbekannte Karte und Kapitelwechsel getestet.
- Abgleich mit einer gemessenen Endspiel-Sitzung: 79 gespeicherte Ereignisse, 137 Nettopunkte.
- PyInstaller übernimmt sowohl chapter_catalog.json als auch
  moral_hints.json über absolute Pfade.
- Windows-GUI und gepackte EXE werden zusätzlich beim Build per
  Selbsttest geprüft. Die P22-Spoiler-Ansicht und automatische Kapitelerkennung wurden auf Windows erfolgreich vom Projektanwender getestet; auch die GitHub-EXE 1.0.0 wurde im Spiel bestätigt. Der Selbsttest misst die
  tatsächliche Tk-Größe für alle 30 Kapitel bei drei Skalierungen und Arbeitsflächen von 1920×1040, 2560×1400 und 3840×2120. Auch die einzelnen Guide-
  Zuordnungen sind nicht vollständig durchgespielt.

## P21: robustere Codeprüfung zur Kapitelerkennung

Quelle: eigene Laufzeitspeicher-Messung mit dem verifizierten EXE-Hash. Alle sieben exakten Signaturen wurden byteweise gegen die
damalige Laufzeitspeicheraufnahme geprüft:

- RVA 0x676199 und 0x20839F (bisherige P13-Prüfstellen)
- RVA 0x519F9, 0x53E27, 0x53EF1 (auto_save-Kontexte)
- RVA 0x54258 (change_map-Kontext)
- RVA 0x74357A (wrong_level-Kontext)

Die RIP-relative Instruktion erreicht in allen Fällen GLOBAL_RVA
0xFBD820, der anschließende Zugriff liest das Feld +0x130. Der
verifizierte Bild-Hash, exakte Übereinstimmung mindestens einer
Signatur pro Prozess, begrenzte Stringlesung, ein exakter Hauptspielpfad
und stabile wiederholte Abfragen bleiben Voraussetzung. Die zwei
bisherigen Signaturen sind in der verifizierten EXE auf der Platte
nicht im selben Bytezustand wie im Laufzeitbericht; ein dynamisch
veränderlicher Codezustand ist plausibel. Welche Signatur(en) beim
konkreten Fehlschlag auf dem Nutzer-PC fehlten, wurde noch nicht
gemessen. Die Wiederholungslogik ist automatisiert getestet.

P22: Die Modusauswahl erfolgt rein im Arbeitsspeicher und startet immer
auf Ausblenden. Die Kapitelerkennung aus P21 wurde vom Nutzer bestätigt.

- Regressionstest: wiederholte Wechsel 200 % → 100 % am angezeigten Tk-Fenster, Dropdowns neu aufgebaut und Zeichengrenzen geprüft.

## Steam-Overlay 1.2.0

- Separate EXE mit demselben Lesemodul und derselben Punkteauswertung wie die Desktop-Version. Keine Änderungen an der Desktop-Oberfläche.
- Nur lokale HTTP-Seite auf 127.0.0.1; getestete Host- und Pfadbeschränkungen, kein externer Zugriff durch den Server.
- Automatische Abfragen, Kapitelwechsel, Spielstand-Rollback, fehlende Daten, aktuelle Kapitel-Aufgaben und Spoiler-Modi automatisiert geprüft.
- Der Steam-Browser-Prototyp mit angeheftetem Fenster und laufender Anzeige wurde vom Nutzer im Spiel bestätigt. Die integrierte Variante muss noch live im Spiel geprüft werden.


## v1.5.3: Revolution – statischer Skript-/Guide-Abgleich

Quelle R: eigene Analyse der Revolution-Leveldaten des unterstützten
Steam-Builds (content09.vfs0 / content10.vfs0) und zugehöriger
Dialogreferenzen; keine Einzelprüfung im laufenden Spiel. Redux-Guide A
beschreibt die sechs Gespräche in Spielreihenfolge (Abschnitt Revolution,
Moral Points 45–50). Die interne Nummerierung entspricht nicht dieser Reihenfolge.

| Interne ID (karma_l06_2_…) | Verknüpftes Signal | Zuordnung | Status |
| --- | --- | --- | --- |
| talk_1 | kolia_dialog_done | Funkmeldung | guide |
| talk_2 | d16_10 | Frontlinie-Gespräch in der Kaserne | guide |
| talk_5 | sc2_6 | Kranführer / Arbeit | guide |
| talk_6 | zc_fin_2 | Vier Prüfungen im Wasserraum | guide |
| talk_3 | patrol_1_go | Gespräch nach Ventilator / Lager | approx |
| talk_4 | fin_8 | MG-Schütze am Ende | approx |
| secrets_visit | ach_old_school | Zwei verknüpfte Bereichstrigger, genaue Auslösung offen | approx |

Die Signale wurden statisch den Ereignisempfängern zugeordnet; die
Dialogreferenzen liefern zusätzliche Indizien, beweisen aber nicht jeden
tatsächlichen Ausführungszweig. Das Geheimnis hat weiterhin keinen
bestätigten konkreten Lösungsweg. Kein zusätzlicher Moralpunkt für
„unsichtbarer Soldat“ aufgenommen: der Redux-Guide unterscheidet den
Erfolg ausdrücklich von einer Moralpunktvergabe. Alle Werte bleiben
unverändert (+7, -10 für Revolution; Korbut separat).

Katalogstand v1.5.3: 113 guide, 32 approx, 5 id (150 IDs).


## Ingame 1.1.3: Facility – Live-Bestätigung

Quelle F: Rückmeldung des Projektanwenders vom 29.12.2026 nach Beobachtung
der Aufgabenmarkierungen im laufenden Spiel. Die zuvor anhand der
Variablennamen angenommene Reihenfolge der sichtbaren Gespräche war falsch.

| Interne ID (karma_l03_2_…) | Beobachtete Handlung | Punkte |
| --- | --- | --- |
| talk_2 | Misshandlung des Soldaten zu Beginn beobachten | +1 |
| talk_3 | Gespräch über die Waffe im Spind | +1 |
| loot_no_kill | Soldaten zum Spind folgen und Waffe nehmen | +3 |
| talk_1 | Elektrikergespräch anhören | +1 |
| farm_no_kill | Ausgang durch das Wandloch im Kühlraum | +2 |
| talk_4 | Gespräch über Pawels Hinrichtung | +1 |

Sechs Beschreibungen von approx zu guide umgestellt (Live-Beleg F).
Die beobachtete Auslösung des ersten Sektorbonus belegt nicht sämtliche
internen Bedingungen für den Bonus. Keine neuen Aussagen über die
beiden weiteren +2-Sektoren, den Offizier oder andere Ereignisse.

Aktueller Quellkatalog: 119 guide, 26 approx, 5 id (150 IDs).
Die Quelldaten bleiben DE/EN und für externe Tracker synchron; das
separate Ingame-Release baut nur die beiden DLLs. Die veröffentlichten
externen EXEs v1.5.3 bleiben unverändert.
