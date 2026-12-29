cmake_minimum_required(VERSION 3.20)
project(MetroExodusMoralTrackerM05 VERSION 0.5.0 LANGUAGES C CXX)
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "Windows MSVC x64 required")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(FetchContent)
# Exact same pinned dependencies as the Last Light release, native DX12 backend.
FetchContent_Declare(minhook GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git GIT_TAG v1.3.4 GIT_SHALLOW TRUE)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/ocornut/imgui.git GIT_TAG v1.91.9b GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(minhook imgui)
set(RENDER_SOURCES src/renderer_dx12.cpp src/hooks_dxgi.cpp src/diagnostics.cpp src/tracker_core.cpp src/tracker_win.cpp src/hud_m04.cpp src/task_graph.cpp src/tasks.cpp src/hud_fonts.cpp
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp)
function(renderer_target tgt)
  target_include_directories(${tgt} PRIVATE src ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
  target_compile_features(${tgt} PRIVATE cxx_std_17)
  target_compile_definitions(${tgt} PRIVATE NOMINMAX)
  target_compile_options(${tgt} PRIVATE /W4 /EHsc /utf-8)
  target_link_libraries(${tgt} PRIVATE minhook d3d12 dxgi d3dcompiler user32 gdi32 dwmapi bcrypt)
endfunction()
add_library(dinput8 SHARED src/proxy.cpp src/proxy.def src/hotkeys_win.cpp ${RENDER_SOURCES})
renderer_target(dinput8)
add_custom_command(TARGET dinput8 POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/MetroExodusMoralTracker.ini" "$<TARGET_FILE_DIR:dinput8>/MetroExodusMoralTracker.ini"
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:dinput8>/licenses"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${imgui_SOURCE_DIR}/LICENSE.txt" "$<TARGET_FILE_DIR:dinput8>/licenses/ImGui-LICENSE.txt"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/licenses/Inter-OFL.txt" "$<TARGET_FILE_DIR:dinput8>/licenses/Inter-OFL.txt"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${minhook_SOURCE_DIR}/LICENSE.txt" "$<TARGET_FILE_DIR:dinput8>/licenses/MinHook-LICENSE.txt")
include(CTest)
foreach(test render_surface hotkeys frame_ring)
  add_executable(${test}_tests tests/${test}.cpp)
  target_include_directories(${test}_tests PRIVATE src)
  target_compile_features(${test}_tests PRIVATE cxx_std_17)
  target_compile_options(${test}_tests PRIVATE /utf-8 /UNDEBUG)
endforeach()
add_test(NAME render_surface_tests COMMAND render_surface_tests)
add_test(NAME frame_ring_tests COMMAND frame_ring_tests)
add_test(NAME hotkeys_tests COMMAND hotkeys_tests "${CMAKE_CURRENT_SOURCE_DIR}/MetroExodusMoralTracker.ini")
add_executable(renderer_warp_tests tests/renderer_warp.cpp ${RENDER_SOURCES})
renderer_target(renderer_warp_tests)
target_compile_definitions(renderer_warp_tests PRIVATE METRO_RENDERER_TEST)
add_test(NAME renderer_warp_tests COMMAND renderer_warp_tests)
set_tests_properties(renderer_warp_tests PROPERTIES TIMEOUT 90 SKIP_RETURN_CODE 77)

add_executable(tracker_tests tests/tracker.cpp src/tracker_core.cpp)
target_include_directories(tracker_tests PRIVATE src)
target_compile_features(tracker_tests PRIVATE cxx_std_17)
target_compile_options(tracker_tests PRIVATE /utf-8 /UNDEBUG)
add_test(NAME tracker_tests COMMAND tracker_tests)

add_executable(tasks_tests tests/tasks.cpp src/tracker_core.cpp src/task_graph.cpp src/tasks.cpp)
target_include_directories(tasks_tests PRIVATE src tests)
target_compile_features(tasks_tests PRIVATE cxx_std_17)
target_compile_options(tasks_tests PRIVATE /utf-8 /UNDEBUG)
add_test(NAME tasks_tests COMMAND tasks_tests)
