cmake_minimum_required(VERSION 3.20)
project(MetroMoralTrackerIngame VERSION 1.1.5 LANGUAGES C CXX)
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Windows MSVC x64 required")
endif()
option(METRO_HUD_ENGLISH "Build the English in-game HUD" OFF)
option(METRO_SAFE_HOOK_STARTUP "Delay startup and batch probe-only presentation hooks" ON)
option(METRO_CRASH_DIAGNOSTIC "Enable dedicated crash checkpoint logging" OFF)
if(METRO_CRASH_DIAGNOSTIC AND NOT METRO_HUD_ENGLISH)
  message(FATAL_ERROR "Crash diagnostic is English only")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Apply CFG to the renderer tests and MinHook as well as the production DLL.
add_compile_options("$<$<CONFIG:Release>:/guard:cf>" "$<$<CONFIG:Release>:/GS>")
add_link_options("$<$<CONFIG:Release>:/GUARD:CF>" "$<$<CONFIG:Release>:/DYNAMICBASE>"
  "$<$<CONFIG:Release>:/HIGHENTROPYVA>" "$<$<CONFIG:Release>:/NXCOMPAT>"
  "$<$<CONFIG:Release>:/INCREMENTAL:NO>")
# Remove unused Dear ImGui features that antivirus heuristics dislike:
# ShellExecute, clipboard access, IME and runtime loading of XInput.
add_compile_definitions(
  IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS
  IMGUI_DISABLE_WIN32_DEFAULT_CLIPBOARD_FUNCTIONS
  IMGUI_DISABLE_WIN32_DEFAULT_IME_FUNCTIONS
  IMGUI_IMPL_WIN32_DISABLE_GAMEPAD)
include(FetchContent)
# Antivirus experiments: "", vtable, no-tracker, no-overlay or minimal.
set(METRO_AV_VARIANT "" CACHE STRING "Antivirus test variant")
FetchContent_Declare(minhook GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git GIT_TAG c3fcafdc10146beb5919319d0683e44e3c30d537)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG f5befd2d29e66809cd1110a152e375a7f1981f06)
if(METRO_AV_VARIANT STREQUAL "vtable")
  FetchContent_MakeAvailable(imgui)
  add_library(minhook STATIC src/vtable/vtable_hook.cpp)
  target_include_directories(minhook PUBLIC src/vtable)
  target_compile_features(minhook PRIVATE cxx_std_17)
  add_compile_definitions(METRO_VTABLE_HOOK=1)
else()
  FetchContent_MakeAvailable(minhook imgui)
endif()
add_library(dinput8 SHARED src/proxy.cpp src/input_forwarding_win.cpp src/proxy.def src/renderer.cpp src/hooks_dxgi.cpp src/game_identity_win.cpp src/tracker.cpp src/hud.cpp src/hud_fonts.cpp src/hotkeys_win.cpp
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp)
# Version information (file properties) for the DLL.
configure_file(src/version.rc.in "${CMAKE_CURRENT_BINARY_DIR}/version.rc" @ONLY)
target_sources(dinput8 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/version.rc")
target_include_directories(dinput8 PRIVATE ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_compile_features(dinput8 PRIVATE cxx_std_17)
target_compile_definitions(dinput8 PRIVATE NOMINMAX)
target_compile_options(dinput8 PRIVATE /W4 /EHsc /utf-8)
target_link_libraries(dinput8 PRIVATE minhook d3d11 d3d12 dxgi user32 dxguid uuid)
target_link_options(dinput8 PRIVATE "$<$<CONFIG:Release>:/Brepro>" "$<$<CONFIG:Release>:/RELEASE>")
if(METRO_SAFE_HOOK_STARTUP OR METRO_CRASH_DIAGNOSTIC)
  target_compile_definitions(dinput8 PRIVATE METRO_SAFE_HOOK_STARTUP=1)
endif()
if(METRO_CRASH_DIAGNOSTIC)
  target_sources(dinput8 PRIVATE src/diagnostic_win.cpp)
  target_compile_definitions(dinput8 PRIVATE METRO_CRASH_DIAGNOSTIC=1)
endif()
if(METRO_AV_VARIANT STREQUAL "no-tracker" OR METRO_AV_VARIANT STREQUAL "minimal")
  get_target_property(sources dinput8 SOURCES)
  list(REMOVE_ITEM sources src/tracker.cpp)
  set_property(TARGET dinput8 PROPERTY SOURCES ${sources} src/variants/no_tracker.cpp)
endif()
if(METRO_AV_VARIANT STREQUAL "no-overlay" OR METRO_AV_VARIANT STREQUAL "minimal")
  get_target_property(sources dinput8 SOURCES)
  list(REMOVE_ITEM sources src/hooks_dxgi.cpp)
  set_property(TARGET dinput8 PROPERTY SOURCES ${sources} src/variants/no_overlay.cpp)
endif()
include(CTest)
add_executable(event_tests tests/events.cpp)
target_include_directories(event_tests PRIVATE src)
target_compile_features(event_tests PRIVATE cxx_std_17)
target_compile_options(event_tests PRIVATE /utf-8 /UNDEBUG)
add_test(NAME event_tests COMMAND event_tests)
add_executable(layout_tests tests/layout.cpp)
target_include_directories(layout_tests PRIVATE src)
target_compile_features(layout_tests PRIVATE cxx_std_17)
target_compile_options(layout_tests PRIVATE /utf-8 /UNDEBUG)
add_test(NAME layout_tests COMMAND layout_tests)
# Headless UI test double: intentionally does not link the real ImGui backend.
add_executable(hud_tests tests/hud.cpp src/hud.cpp)
target_include_directories(hud_tests PRIVATE tests/mock src)
target_compile_features(hud_tests PRIVATE cxx_std_17)
target_compile_options(hud_tests PRIVATE /utf-8 /UNDEBUG)
add_test(NAME hud_tests COMMAND hud_tests)
add_executable(forecast_tests tests/forecast.cpp)
target_include_directories(forecast_tests PRIVATE src)
target_compile_features(forecast_tests PRIVATE cxx_std_17)
target_compile_options(forecast_tests PRIVATE /utf-8 /UNDEBUG)
add_test(NAME forecast_tests COMMAND forecast_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/forecast_reference.tsv")

add_executable(hotkey_tests tests/hotkeys.cpp)
target_include_directories(hotkey_tests PRIVATE src)
target_compile_features(hotkey_tests PRIVATE cxx_std_17)
target_compile_options(hotkey_tests PRIVATE /utf-8 /UNDEBUG)
add_test(NAME hotkey_tests COMMAND hotkey_tests "${CMAKE_CURRENT_SOURCE_DIR}/MetroMoralTracker.ini")
# Surface policy tests run without a game or graphics device.
add_executable(render_surface_tests tests/render_surface.cpp)
target_include_directories(render_surface_tests PRIVATE src)
target_compile_features(render_surface_tests PRIVATE cxx_std_17)
target_compile_options(render_surface_tests PRIVATE /utf-8 /UNDEBUG)
add_test(NAME render_surface_tests COMMAND render_surface_tests)
# Exercise the exact production draw/reinitialization path with real DX11 WARP
# back buffers and Dear ImGui, on a CPU software device (no installed game).
add_executable(renderer_dx11_tests tests/renderer_dx11.cpp src/renderer.cpp src/hooks_dxgi.cpp
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp)
target_include_directories(renderer_dx11_tests PRIVATE src ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_compile_features(renderer_dx11_tests PRIVATE cxx_std_17)
target_compile_definitions(renderer_dx11_tests PRIVATE NOMINMAX METRO_RENDERER_TEST)
target_compile_options(renderer_dx11_tests PRIVATE /utf-8 /UNDEBUG /EHsc)
target_link_libraries(renderer_dx11_tests PRIVATE minhook d3d11 d3d12 dxgi user32)
add_test(NAME renderer_dx11_tests COMMAND renderer_dx11_tests)
set_tests_properties(renderer_dx11_tests PROPERTIES TIMEOUT 90)
if(METRO_SAFE_HOOK_STARTUP OR METRO_CRASH_DIAGNOSTIC)
  target_compile_definitions(renderer_dx11_tests PRIVATE METRO_SAFE_HOOK_STARTUP=1)
endif()
if(METRO_CRASH_DIAGNOSTIC)
  target_sources(renderer_dx11_tests PRIVATE src/diagnostic_win.cpp)
  target_compile_definitions(renderer_dx11_tests PRIVATE METRO_CRASH_DIAGNOSTIC=1)
  add_executable(diagnostic_log_tests tests/diagnostic_log.cpp src/diagnostic_win.cpp)
  target_include_directories(diagnostic_log_tests PRIVATE src)
  target_compile_features(diagnostic_log_tests PRIVATE cxx_std_17)
  target_compile_definitions(diagnostic_log_tests PRIVATE NOMINMAX METRO_CRASH_DIAGNOSTIC=1)
  target_compile_options(diagnostic_log_tests PRIVATE /utf-8 /UNDEBUG /EHsc)
  set_target_properties(diagnostic_log_tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/diagnostic-log-test")
  add_test(NAME diagnostic_log_tests COMMAND diagnostic_log_tests)
  set_tests_properties(diagnostic_log_tests PROPERTIES TIMEOUT 90)
endif()
if(METRO_SAFE_HOOK_STARTUP OR METRO_CRASH_DIAGNOSTIC)
  add_executable(startup_window_tests tests/startup_window.cpp)
  target_include_directories(startup_window_tests PRIVATE src)
  target_compile_features(startup_window_tests PRIVATE cxx_std_17)
  target_compile_options(startup_window_tests PRIVATE /utf-8 /UNDEBUG)
  target_link_libraries(startup_window_tests PRIVATE user32)
  add_test(NAME startup_window_tests COMMAND startup_window_tests)
endif()

# Test rejection of unknown host executables, including the correct file name
# with no matching live reference, using the exact production validation function.
foreach(target game_identity_tests game_identity_wrong_reference_tests)
  add_executable(${target} tests/game_identity.cpp src/game_identity_win.cpp)
  target_include_directories(${target} PRIVATE src)
  target_compile_features(${target} PRIVATE cxx_std_17)
  target_compile_options(${target} PRIVATE /utf-8 /UNDEBUG /EHsc)
  add_test(NAME ${target} COMMAND ${target})
endforeach()
set_target_properties(game_identity_wrong_reference_tests PROPERTIES
  OUTPUT_NAME metro RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/wrong-reference")
target_compile_definitions(game_identity_wrong_reference_tests PRIVATE EXPECT_METRO_NAME=1)

# Load the actual packaged proxy in an unrelated executable. It must forward
# correctly and remain unloadable (no pinned module or background worker).
add_executable(proxy_forwarding_tests tests/proxy_forwarding.cpp)
target_compile_features(proxy_forwarding_tests PRIVATE cxx_std_17)
target_compile_options(proxy_forwarding_tests PRIVATE /utf-8 /UNDEBUG)
target_link_libraries(proxy_forwarding_tests PRIVATE dxguid uuid)
add_dependencies(proxy_forwarding_tests dinput8)
add_test(NAME proxy_forwarding_tests COMMAND proxy_forwarding_tests "$<TARGET_FILE:dinput8>")

# Verify the exact production dispatcher and system-class-factory fallback,
# including real initialized ANSI/Unicode objects and controlled recursion.
add_executable(input_forwarding_tests tests/input_forwarding.cpp src/input_forwarding_win.cpp)
target_include_directories(input_forwarding_tests PRIVATE src)
target_compile_features(input_forwarding_tests PRIVATE cxx_std_17)
target_compile_options(input_forwarding_tests PRIVATE /utf-8 /UNDEBUG /EHsc)
target_link_libraries(input_forwarding_tests PRIVATE dxguid uuid)
add_test(NAME input_forwarding_tests COMMAND input_forwarding_tests)
set_tests_properties(input_forwarding_tests PROPERTIES TIMEOUT 60)

# Put the template next to the DLL for easy installation.
add_custom_command(TARGET dinput8 POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/MetroMoralTracker.ini" "$<TARGET_FILE_DIR:dinput8>/MetroMoralTracker.ini")

# All code that consumes the localized catalog must see the same language.
if(METRO_HUD_ENGLISH)
  foreach(target dinput8 event_tests layout_tests hud_tests forecast_tests hotkey_tests renderer_dx11_tests)
    target_compile_definitions(${target} PRIVATE METRO_HUD_ENGLISH=1)
  endforeach()
endif()
