# Metro Exodus Enhanced Edition – Moral Tracker M05

Native Windows x64 DX12 HUD, beta. M05 minimizes spoilers by showing only
chapter names and chapter outcomes instead of companion names.
The M04 hint layout replaces pagination with two complete,
adaptive hint panels: positive awards and neutral advice, and negative events.
All 47 catalog rows remain available with complete descriptions (15 Volga,
13 Caspian, 19 Taiga). Panels fit the current viewport, prefer the existing
font sizes and reduce only when necessary. Font layout is cached on state or
viewport changes. F11 opens/closes hints, F10 toggles HUD; F9 is reserved for
the game. Old INI bindings using F9 are safely mapped to the new defaults
without editing the user's file; previous/next-page keys are ignored.
Hints remain hidden by default and reset on chapter/player/loading transition.

M03's memory reader, signed point model, named task and debit recognition,
and M01/M02 renderer recovery are unchanged. Only the known registered graph
table is searched. No game functions, save writes, network service, or
process-wide memory scan. All marks require matching observations and point
accounting. Unknown/streamed-out/ambiguous states do not retain stale marks.
Yellow means provisional or unclear, red with explicit caption means a
deduction, not necessarily independently live-confirmed. Some task names or
conditions are still provisional and missing task attribution is expected.

HUD: high contrast, 17 px body and 18 px task titles at default 1080p when
space permits; automatic resolution scaling and optional ScalePercent.
Regional targets: Volga 1, Caspian 70 (estimate until independent live counter
cross-check), Taiga 16. Chapter outcome prognosis remains provisional for negative
outcomes. Loading transitions filtered where recognizable, not guaranteed
for every possible transition.

Build: CMake + MSVC Windows x64. Pinned dependencies: MinHook v1.3.4, Dear
ImGui v1.91.9b; bundled Inter font (SIL OFL, license included).
GitHub tests verify all catalog rows, viewport bounds, full-size task body
text, filtering on hide, and DX12 WARP transitions/position at 1080p/1440p.
See INSTALL_M05.txt. Game testing still required.
