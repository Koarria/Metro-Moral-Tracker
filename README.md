# Metro Exodus Enhanced Edition – Moral Tracker M03

Native Windows x64 DX12 HUD, beta. M03 adds the full P17 player-facing task
catalog (47 rows), conservative regional graph recognition and named Caspian
award/counter/failure detection. The signed score reader and DX12 rendering
recovery are inherited from M02. No game functions, save writes, network
service, or process-wide memory scan. Only the known registered graph table
is searched, from the background reader; known locators are revalidated.
All marks require two matching observations plus independent point accounting.
Unknown/streamed-out/ambiguous states do not retain stale marks.
Yellow means provisional or unclear, red with explicit caption means a
deduction, not necessarily independently live-confirmed. Some task names or
conditions are still provisional and missing task attribution is expected.

HUD: higher contrast and 17–20 px text at 1080p; automatic resolution scaling,
optional ScalePercent in INI. F9 hints, F10 HUD, PageUp/PageDown for pages.
Hints initially hidden; reset on chapter/player/loading transition.

Regional targets: Volga 1, Caspian 70 (estimate until independent live counter
cross-check), Taiga 16. Companion prognosis remains provisional for negative
outcomes. Loading transitions filtered where recognizable, not guaranteed
for every possible transition.

Build: CMake + MSVC Windows x64. Pinned dependencies: MinHook v1.3.4, Dear
ImGui v1.91.9b; bundled Inter font (SIL OFL, license included).
GitHub workflows build and test DLL including registered-graph fixtures,
DX12 WARP renderer transitions at 1080p/1440p and hint navigation.
See INSTALL_M03.txt. Game testing still required.
