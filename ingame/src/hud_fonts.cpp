// Uses the Segoe UI fonts of Windows instead of the embedded Inter fonts.
#include <windows.h>
#include <string>
#include "imgui.h"
namespace {
// Segoe UI draws smaller than the former Inter font at the same size. It is
// rasterized larger, while the HUD keeps using its unchanged layout sizes.
constexpr float segoeScale = 1.17f;
// Keeps the baseline where it was (fraction of the layout size).
constexpr float segoeShift = -0.149f;
}
void hud_load_fonts(ImFont*& regular, ImFont*& bold) {
    auto* atlas = ImGui::GetIO().Fonts;
    char windows[MAX_PATH]{};
    const UINT n = GetWindowsDirectoryA(windows, MAX_PATH);
    bool regularScaled = false, boldScaled = false;
    auto load = [&](const char* file, float size, bool& scaled) -> ImFont* {
        if (!n || n >= MAX_PATH) return nullptr;
        const std::string path = std::string(windows) + "\\Fonts\\" + file;
        if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) return nullptr;
        ImFontConfig cfg;
        scaled = std::string(file).rfind("segoe", 0) == 0;
        if (scaled) cfg.GlyphOffset.y = static_cast<float>(static_cast<int>(size * segoeShift - 0.5f));
        return atlas->AddFontFromFileTTF(path.c_str(), scaled ? size * segoeScale : size,
                                         &cfg, atlas->GetGlyphRangesDefault());
    };
    // Arial and Tahoma are fallbacks, e.g. for Wine/Proton.
    regular = bold = nullptr;
    for (const char* file : {"segoeui.ttf", "arial.ttf", "tahoma.ttf"})
        if (!regular) regular = load(file, 26.f, regularScaled);
    for (const char* file : {"segoeuib.ttf", "arialbd.ttf", "tahomabd.ttf"})
        if (!bold) bold = load(file, 32.f, boldScaled);
    if (!regular) { regular = atlas->AddFontDefault(); regularScaled = false; }
    if (!bold) { bold = regular; boldScaled = false; }
    // The override must happen after the atlas has been built.
    if (atlas->Build()) {
        if (regularScaled) regular->FontSize = 26.f;
        if (boldScaled) bold->FontSize = 32.f;
    }
}
