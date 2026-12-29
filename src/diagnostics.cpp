#define WIN32_LEAN_AND_MEAN
#include "diagnostics.h"
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

namespace {
std::mutex lock;
std::wstring path;
bool enabled=false;
}
void diagnostic_init(HMODULE module) noexcept {
    try {
        wchar_t name[32768]{};
        DWORD n=GetModuleFileNameW(module,name,32768);
        if(!n||n>=32768)return;
        std::wstring dir(name,n);
        auto p=dir.find_last_of(L"\\/");
        if(p==std::wstring::npos)return;
        dir.resize(p+1);
        std::lock_guard<std::mutex> guard(lock);
        const auto ini=dir+L"MetroExodusMoralTracker.ini";
        enabled=GetPrivateProfileIntW(L"Development",L"Diagnostics",1,ini.c_str())!=0;
        if(!enabled)return;
        path=dir+L"MetroExodus_M05.log";
        HANDLE f=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                             nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f!=INVALID_HANDLE_VALUE)CloseHandle(f);else enabled=false;
    } catch(...) {}
}
void diagnostic(const char* fmt, ...) noexcept {
    try {
        std::lock_guard<std::mutex> guard(lock);
        if(!enabled)return;
        char message[768]{};
        va_list args;
        va_start(args,fmt);
        vsnprintf(message,sizeof(message),fmt,args);
        va_end(args);
        char line[864]{};
        SYSTEMTIME now{};GetLocalTime(&now);
        int n=snprintf(line,sizeof(line),"%02u:%02u:%02u | %s\r\n",
                       unsigned(now.wHour),unsigned(now.wMinute),unsigned(now.wSecond),message);
        if(n<=0||n>=int(sizeof(line)))return;
        HANDLE f=CreateFileW(path.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
                             nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE)return;
        DWORD done=0;WriteFile(f,line,DWORD(n),&done,nullptr);CloseHandle(f);
    } catch(...) {}
}
