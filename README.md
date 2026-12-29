# Metro Exodus Enhanced Edition – Moral Tracker M02

Native Windows x64 DX12 HUD, beta. M02 adds a bounded, read-only port of the
tested Python P17 memory reader and regional/companion model, using the M01
renderer and device/swapchain recovery. The game executable is SHA-256 checked
and exact code signatures / accessor / vector / string bounds are validated.
No memory scanning, game functions, external process, network service or save
writes. Rendering uses an independent snapshot from a background worker.

Regional targets: Volga 1, Caspian 70 (estimate until counter cross-check),
Taiga 16. Marker-based companion forecast remains provisional for negative
outcomes. Loading transitions are filtered where recognizable, not guaranteed
for every possible transition. Individual hint/event tracking is planned for
a later milestone.

Build: CMake + MSVC Windows x64. Pinned dependencies: MinHook v1.3.4, Dear
ImGui v1.91.9b; bundled Inter font (SIL OFL, license included). The GitHub
workflow builds and tests the DLL and packages the files. See INSTALL_M02.txt.
