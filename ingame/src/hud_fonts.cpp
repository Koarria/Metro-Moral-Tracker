// Uses the Segoe UI fonts of Windows instead of the embedded Inter fonts.
#include <windows.h>
#include <string>
#include "imgui.h"
void hud_load_fonts(ImFont*& regular, ImFont*& bold) {
    auto* atlas = ImGui::GetIO().Fonts;
    char windows[MAX_PATH]{};
    const UINT n = GetWindowsDirectoryA(windows, MAX_PATH);
    regular = bold = nullptr;
    if (n && n < MAX_PATH) {
        const std::string fonts = std::string(windows) + "\\Fonts\\";
        auto load = [&](const char* file, float size) -> ImFont* {
            const std::string path = fonts + file;
            if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) return nullptr;
            return atlas->AddFontFromFileTTF(path.c_str(), size, nullptr, atlas->GetGlyphRangesDefault());
        };
        // Arial and Tahoma are fallbacks, e.g. for Wine/Proton.
        for (const char* file : {"segoeui.ttf", "arial.ttf", "tahoma.ttf"})
            if (!regular) regular = load(file, 26.f);
        for (const char* file : {"segoeuib.ttf", "arialbd.ttf", "tahomabd.ttf"})
            if (!bold) bold = load(file, 32.f);
    }
    if (!regular) regular = atlas->AddFontDefault();
    if (!bold) bold = regular;
}
