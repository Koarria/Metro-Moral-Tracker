#define WIN32_LEAN_AND_MEAN
#include "hotkeys_win.h"
#include <string>

hotkeys::Settings load_settings(HMODULE module){
    using namespace hotkeys;
    Settings settings;
    try{
        wchar_t modulePath[32768]{};
        DWORD n=GetModuleFileNameW(module,modulePath,32768);
        if(!n||n>=32768)return settings;
        std::wstring path(modulePath,n);
        auto slash=path.find_last_of(L"\\/");
        if(slash==std::wstring::npos)return settings;
        path.resize(slash+1);
        path+=L"MetroExodusMoralTracker.ini";
        HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
            nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE){
            if(GetLastError()==ERROR_FILE_NOT_FOUND){
                // CREATE_NEW is deliberate: never overwrite the user's settings.
                HANDLE out=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
                if(out!=INVALID_HANDLE_VALUE){
                    DWORD written=0;
                    WriteFile(out,defaultIni,static_cast<DWORD>(sizeof(defaultIni)-1),&written,nullptr);
                    CloseHandle(out);
                }
            }
        }else{
            // Bounded buffer: config files are small, no unbounded allocation.
            char data[16385]{};DWORD got=0;
            bool ok=ReadFile(f,data,static_cast<DWORD>(sizeof(data)),&got,nullptr)!=FALSE;
            CloseHandle(f);
            if(ok&&got<sizeof(data)){
                const auto parsed=parse_ini(std::string_view(data,got));
                settings={parsed.keys,parsed.position,parsed.scale};
            }
        }
    }catch(...){settings={};}
    return settings;
}
