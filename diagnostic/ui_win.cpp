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
#include "runtime_win.h"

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
std::wstring choose_report() {
    std::array<wchar_t,32768> path{};
    constexpr wchar_t default_name[]=L"MetroLL_Compatibility_Report_v1.2.0.txt";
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
        L"This tool checks whether your copy of Metro: Last Light Redux may work with the Moral Tracker.\n\n"
        L"1. Start Metro: Last Light Redux and load a campaign checkpoint.\n"
        L"2. Leave the game running and switch back to this window (Alt+Tab).\n"
        L"3. Click OK. The tool finds metro.exe automatically.\n"
        L"   Prefer a checkpoint where you have already earned moral points.\n"
        L"   Please wait: the extended scan may take a little while.\n"
        L"4. Save the text report. Copy and paste its contents for the mod developer.\n\n"
        L"Only read access is used. No files are uploaded, no game files are changed, and no administrator rights are needed.",
        title,MB_OKCANCEL|MB_ICONINFORMATION|MB_SETFOREGROUND);
    if(initial!=IDOK)return 0;
    try {
        std::string text;
        for(;;){
            HCURSOR old=SetCursor(LoadCursorW(nullptr,IDC_WAIT));
            try{
                text=diagnose_running_game();SetCursor(old);
                break;
            }catch(const std::exception& e){
                SetCursor(old);
                auto msg=wide(e.what())+L"\n\nClick Retry when the game is running and a campaign checkpoint is loaded.";
                if(MessageBoxW(nullptr,msg.c_str(),title,MB_RETRYCANCEL|MB_ICONWARNING|MB_SETFOREGROUND)!=IDRETRY)return 0;
            }catch(...){SetCursor(old);throw;}
        }
        message(L"Analysis finished. Click OK to save the text report. You do not need to send your game executable.",MB_OK|MB_ICONINFORMATION);
        for(;;){
            auto output=choose_report();
            if(output.empty())return 0;
            if(!txt_extension(output)){
                message(L"Please choose a filename ending in .txt.",MB_OK|MB_ICONWARNING);continue;
            }
            try{save_text_new(output,text);}
            catch(const std::exception& e){message(wide(e.what()).c_str(),MB_OK|MB_ICONWARNING);continue;}
            message(L"Report saved. Open the saved TXT file, press Ctrl+A and Ctrl+C, and paste the text for the mod developer. You can now close this tool.",MB_OK|MB_ICONINFORMATION);
            return 0;
        }
    }catch(const std::exception& e){message(wide(e.what()).c_str(),MB_OK|MB_ICONERROR);return 1;}
    catch(...){message(L"An unexpected error occurred. Please contact the mod developer.",MB_OK|MB_ICONERROR);return 1;}
}
