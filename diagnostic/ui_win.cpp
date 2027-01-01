#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <array>
#include <algorithm>
#include <iterator>
#include <string>
#include <stdexcept>
#include "win_io.h"
#include "../ingame/src/game_identity.h"

namespace {
constexpr wchar_t title[]=L"Metro: Last Light Redux - Compatibility diagnostic";
std::wstring wide(const char* s) {
    std::wstring out;
    while(*s) out.push_back(static_cast<unsigned char>(*s++));
    return out;
}
void message(const wchar_t* text, UINT flags) {
    MessageBoxW(nullptr,text,title,flags|MB_SETFOREGROUND);
}
std::wstring choose_game() {
    std::array<wchar_t,32768> path{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize=sizeof(dialog);
    dialog.lpstrTitle=L"Select the game's metro.exe";
    dialog.lpstrFilter=L"Last Light Redux (metro.exe)\0metro.exe\0Windows programs (*.exe)\0*.exe\0\0";
    dialog.lpstrFile=path.data(); dialog.nMaxFile=static_cast<DWORD>(path.size());
    dialog.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if (GetOpenFileNameW(&dialog)) return path.data();
    if (CommDlgExtendedError()) throw std::runtime_error("Could not open the file selection dialog.");
    return {};
}
std::wstring choose_report() {
    std::array<wchar_t,32768> path{};
    constexpr wchar_t default_name[]=L"MetroLL_Compatibility_Report.txt";
    std::copy(std::begin(default_name),std::end(default_name),path.begin());
    PWSTR desktop=nullptr;
    std::wstring start;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop,0,nullptr,&desktop)) && desktop) start=desktop;
    if (desktop) CoTaskMemFree(desktop);
    OPENFILENAMEW dialog{};
    dialog.lStructSize=sizeof(dialog);
    dialog.lpstrTitle=L"Save your diagnostic report";
    dialog.lpstrFilter=L"Text report (*.txt)\0*.txt\0\0";
    dialog.lpstrFile=path.data(); dialog.nMaxFile=static_cast<DWORD>(path.size());
    dialog.lpstrDefExt=L"txt"; dialog.lpstrInitialDir=start.empty()?nullptr:start.c_str();
    dialog.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|OFN_NOTESTFILECREATE;
    if (GetSaveFileNameW(&dialog)) return path.data();
    if (CommDlgExtendedError()) throw std::runtime_error("Could not open the save dialog.");
    return {};
}
bool txt_extension(const std::wstring& path) {
    if (path.size()<4) return false;
    auto end=path.substr(path.size()-4);
    for (auto& ch:end) if(ch>=L'A'&&ch<=L'Z') ch+=L'a'-L'A';
    return end==L".txt";
}
}

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    using namespace metrodiag;
    const auto initial=MessageBoxW(nullptr,
        L"This tool checks whether your copy of Metro: Last Light Redux may be compatible with the Moral Tracker.\n\n"
        L"1. Close the game.\n"
        L"2. Find the game installation folder using Epic Games Launcher, GOG Galaxy or Steam.\n"
        L"3. Click OK and select metro.exe (not MetroLL.exe).\n"
        L"4. Save the text report and send it to the mod developer.\n\n"
        L"The game is not started or changed. No files are uploaded. No administrator rights are needed.",
        title,MB_OKCANCEL|MB_ICONINFORMATION|MB_SETFOREGROUND);
    if (initial!=IDOK) return 0;
    try {
        for (;;) {
            auto game=choose_game();
            if (game.empty()) return 0;
            if (!game_identity::supported_name(game)) {
                message(L"Please select metro.exe from the Last Light Redux installation folder. MetroLL.exe is the older, non-Redux edition.",MB_OK|MB_ICONWARNING);
                continue;
            }
            Bytes data;
            std::string digest;
            try {data=read_game_file(game);digest=sha256_bytes(data);}
            catch (const std::exception& e) {message(wide(e.what()).c_str(),MB_OK|MB_ICONWARNING);continue;}
            const auto result=analyze(data);
            const auto text=report(data,digest,result);
            if (!result.valid) {
                const auto msg=L"The selected file could not be recognized as a valid 64-bit executable.\n\n"+wide(result.error.c_str())+
                    L"\n\nWould you like to save the diagnostic report anyway?";
                if (MessageBoxW(nullptr,msg.c_str(),title,MB_YESNO|MB_ICONWARNING|MB_SETFOREGROUND)!=IDYES) continue;
            } else {
                message(L"Analysis finished. Click OK to save the report. You do not need to send your game executable.",MB_OK|MB_ICONINFORMATION);
            }
            for (;;) {
                auto output=choose_report();
                if (output.empty()) return 0;
                if (!txt_extension(output)) {
                    message(L"Please choose a filename ending in .txt.",MB_OK|MB_ICONWARNING);
                    continue;
                }
                try {save_text_new(output,text);}
                catch (const std::exception& e) {message(wide(e.what()).c_str(),MB_OK|MB_ICONWARNING);continue;}
                message(L"Report saved successfully. Please send only the saved .txt file to the mod developer. You can now close this tool.",MB_OK|MB_ICONINFORMATION);
                return 0;
            }
        }
    } catch (const std::exception& e) {
        message(wide(e.what()).c_str(),MB_OK|MB_ICONERROR);return 1;
    } catch (...) {
        message(L"An unexpected error occurred. Please contact the mod developer.",MB_OK|MB_ICONERROR);return 1;
    }
}
