# Metro Exodus – Native DX12 M01

## Basis

Last-Light-Quellcode (Koarria/Metro-Moral-Tracker), Commit
`3b1c6d91a3f04d006beb20e17492555022811bec`:
`render_surface.h` und die dazugehörigen Oberflächenwechsel-Tests unverändert
übernommen. Hotkey-Parser und Konfiguration übernommen, eigener INI-Dateiname.
CMake-Abhängigkeiten wie in Last Light: MinHook v1.3.4 (BSD-2-Clause),
Dear ImGui v1.91.9b (MIT); Lizenzdateien werden beim Build mitgeliefert.
Das Last-Light-Repository selbst wurde nicht verändert.

Die bereitgestellte Enhanced-EXE hat SHA-256
`4cd2d25479ff0b574e89bcb0351f73028bf3a232762423a5a24a5b206170f572`.
Ihre Importtabelle enthält DINPUT8.dll / DirectInput8Create. M01 beschränkt
den Rendererstart auf MetroExodus.exe, prüft aber noch keine Spielspeicher-
Offsets und erzwingt deshalb nicht diesen Hash. Nur dieser Build ist Ziel
des geplanten Live-Tests.

## Umsetzung

- DirectInput8-Proxy leitet DirectInput8Create an die echte Systembibliothek
  weiter. Ein nach DllMain gestarteter Worker versucht die DXGI-Factory-Hooks
  möglichst früh zu installieren; der DirectInput-Aufruf ist ein zusätzlicher
  Initialisierungsweg. Im Loader wird nicht auf den Worker gewartet.
- DXGI-Factory- und CreateSwapChain-/CreateSwapChainForHwnd-Hooks erfassen
  die wirklich für jede DX12-Swapchain übergebene direkte Command Queue.
  Zuordnung über einen eigenen DXGI-Private-Data-Schlüssel mit COM-Lebensdauer,
  Geräteidentität wird erneut geprüft. Keine "zuletzt beobachtete Queue" und
  kein Zeichnen mit der Queue der versteckten Testswapchain.
- Neue echte Swapchains installieren ihre jeweiligen Present-/Present1-,
  ResizeBuffers-/ResizeBuffers1-, SetFullscreenState- und SetColorSpace1-
  Einstiegspunkte. Hook-Targets werden pro Funktionssignatur dedupliziert;
  jeder Slot besitzt seinen eigenen Trampolinzeiger. MinHook-Konflikte oder
  eine nicht eindeutig zuordenbare Queue führen zu keinem erzwungenen Draw.
- Originale Selection/Retry-Policy aus Last Light: bestehende Oberfläche
  priorisieren, beim Wechsel oder ungültiger/alter Oberfläche umschalten.
  Backend-Schlüssel umfasst auch Queue, Puffergröße, Format, Anzahl und
  beobachteten Farbraum. Kein dauerhaft gehaltener Swapchain-/Backbuffer-COM-
  Verweis. Vor Resize/Vollbildwechsel alte eigene Ressourcen nach Fence
  freigeben. Neuaufbau nach Geräte-/Fenster-/Format-/Pufferwechsel.
- Je in-flight Overlay-Frame eigene Allocator-/Commandlist-/RTV-Ressourcen;
  Frame-Ring läuft synchron zur Dear-ImGui-Aufrufreihenfolge, nicht zum
  potenziell abweichenden Backbuffer-Index. Fence geprüft vor Wiederverwendung.
  Keine GPU-Warteoperation in normalen Frames; bei belegt wird ein HUD-Frame
  ausgelassen. Bei Grafikwechsel nur begrenztes Warten; Font-Upload des
  unveränderten ImGui-Backends bei Neuinitialisierung ist synchron.
- Backbuffer von PRESENT nach RENDER_TARGET und zurück, keine Clears oder
  Änderungen an der Game-Commandlist. Original-Present mit Originalparametern.
  DXGI_PRESENT_TEST und DO_NOT_WAIT werden übersprungen.
- M01 zeichnet nur Testtext und liest keine Spieldaten. F9/F10 bleiben bei
  Neuinitialisierung erhalten. Diagnosen lokal optional in MetroExodus_M01.log.

## Einschränkungen / zu verifizieren

Der native Windows-Build konnte in der Linux-Umgebung nicht ausgeführt werden.
Drei portable C++-Testprogramme erfolgreich ausgeführt: Last-Light-
Oberflächenwahl, Hotkeys/INI, neuer Frame-Ring. Der WARP-Test wird auf dem
Windows-PC zusammen mit der DLL kompiliert und prüft tatsächliche Present-
Submissions, ResizeBuffers mit 2→3 Puffern und neue Swapchain/neue Queue.
Das ersetzt keinen Test in Metro Exodus Enhanced Edition.

Falls das Spiel die echte Swapchain vor der frühen Initialisierung erstellt,
kann M01 deren Queue nicht sicher rekonstruieren. Es wartet dann auf die
nächste beobachtete Erstellung bzw. einen eindeutigen ResizeBuffers1-Aufruf.
Das ist absichtliches Fail-closed-Verhalten. Auch nicht beobachtete
Render-Wrapper, andere Mods, spezielle Multi-Queue/Multi-GPU-Wechsel oder
dauerhafte DO_NOT_WAIT-Präsentation sind noch nicht verifiziert.
DXGI-Farbraum und HDR-Farbhelligkeit sind noch keine vollständig validierte
HDR-Lösung. Framerate- und Kompatibilitätsmessungen im echten Spiel folgen.
Keine Garantie für alle Grafikeinstellungen vor dem Ingame-Test.

## Nächster Schritt

M02: P17-Ausleselogik in C++ portieren: verifizierter EXE-Hash,
stabile Snapshots, aktuelles Gebiet und Begleiterstatus. Danach M03 für
Aufgabenmarkierungen und 47 Beschreibungen; keine neuen Speicheradressen
raten, vorhandene Tests und dokumentierte Beobachtungen nutzen.

API-Referenzen:
- Microsoft: https://learn.microsoft.com/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgifactory2-createswapchainforhwnd
- Microsoft: https://learn.microsoft.com/windows/win32/api/dxgi1_4/nf-dxgi1_4-idxgiswapchain3-resizebuffers1
- Microsoft: https://learn.microsoft.com/windows/win32/api/dxgi/nf-dxgi-idxgiobject-getprivatedata
- Microsoft: https://learn.microsoft.com/windows/win32/direct3d12/creating-a-basic-direct3d-12-component
- ImGui 1.91.9b: https://github.com/ocornut/imgui/blob/v1.91.9b/backends/imgui_impl_dx12.h
