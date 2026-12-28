Metro Moral Tracker 1.4.1 – Deutsche Diagnoseversion
Nur zum Eingrenzen des verschwindenden HUDs nach dem Intro.

1. Metro Last Light Redux vollständig beenden.
2. Die bisherige dinput8.dll im Spielordner sichern (aus dem Spielordner
   herauskopieren). Die Diagnose-dinput8.dll an ihrer Stelle neben metro.exe
   ablegen. Die vorhandene MetroMoralTracker.ini unverändert lassen.
3. Das Spiel wie gewohnt starten. Auflösung, FOV-Mod und OBS unverändert lassen.
4. Intro vollständig laufen lassen. Sobald das Hauptmenü erscheint,
   mindestens 15 Sekunden warten.
5. Die HUD-Taste (standardmäßig F10) einmal drücken, 2 Sekunden warten
   und erneut drücken. Wenn möglich kurz einen Spielstand laden.
6. Das Spiel regulär beenden.
7. MetroMoralTracker-Diagnostic.log aus dem Spielordner weitergeben.
   Falls dort keine Logdatei liegt: in Windows Win+R drücken, %TEMP% eingeben
   und dort nach MetroMoralTracker-Diagnostic.log suchen.
8. Die ursprüngliche dinput8.dll wieder einsetzen.

Die Logdatei wird bei jedem Spielstart überschrieben (maximal 2 MiB).
Sie enthält technische Informationen zu DirectX, Hooks, Fenster- und
Backbuffer-Größen, HUD-Tastenereignissen und Renderstatus. Keine Spielstände,
Benutzernamen, Dateipfade oder Screenshots werden protokolliert.
Es werden keine Informationen über das Netzwerk übertragen.

Die Diagnoseversion basiert auf dem regulären 1.4.1-Renderer.
Sie ist kein Nachweis dafür, dass der konkrete Fehler beim Spieler behoben ist.
