#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cwchar>
#include <iterator>
#include <cstring>
#include "diagnostic.h"

namespace diagnostic {
namespace {
constexpr wchar_t filename[]=L"MetroMoralTracker-Diagnostic.txt";
constexpr unsigned maxLines=1600;
SRWLOCK lock=SRWLOCK_INIT;
HANDLE file=INVALID_HANDLE_VALUE;
bool attempted=false;
ULONGLONG startTime=0;
unsigned sequence=0;
struct Guard {
    Guard() noexcept { AcquireSRWLockExclusive(&lock); }
    ~Guard() { ReleaseSRWLockExclusive(&lock); }
};

bool write_line(const char* line,DWORD n) noexcept {
    DWORD written=0;
    return WriteFile(file,line,n,&written,nullptr)&&written==n&&FlushFileBuffers(file);
}
void log_locked(const char* label,bool hasCode,std::uint32_t code) noexcept {
    if(file==INVALID_HANDLE_VALUE||sequence>=maxLines)return;
    char line[512]{};
    const auto elapsed=GetTickCount64()-startTime;
    ++sequence;
    const char* message=sequence==maxLines?"LOG CAP REACHED - further records omitted":label;
    int n=hasCode&&sequence<maxLines
        ? std::snprintf(line,sizeof(line),"[%04u +%llums T%lu] %s | code=0x%08lX\r\n",
            sequence,static_cast<unsigned long long>(elapsed),GetCurrentThreadId(),message,
            static_cast<unsigned long>(code))
        : std::snprintf(line,sizeof(line),"[%04u +%llums T%lu] %s\r\n",
            sequence,static_cast<unsigned long long>(elapsed),GetCurrentThreadId(),message);
    if(n<=0||n>=static_cast<int>(sizeof(line))||!write_line(line,static_cast<DWORD>(n))){
        CloseHandle(file);file=INVALID_HANDLE_VALUE;
    }
}
bool append_filename(wchar_t* path,size_t size,DWORD prefix) noexcept {
    if(!prefix||prefix>=size)return false;
    if(path[prefix-1]!=L'\\'&&path[prefix-1]!=L'/'){
        if(prefix+1>=size)return false;
        path[prefix++]=L'\\';
    }
    if(prefix+std::size(filename)>size)return false;
    std::memcpy(path+prefix,filename,sizeof(filename));
    return true;
}
HANDLE open_report(const wchar_t* path) noexcept {
    return CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr);
}
bool same_directory(const wchar_t* a,const wchar_t* b) noexcept {
    const auto sa=std::wcsrchr(a,L'\\'),sb=std::wcsrchr(b,L'\\');
    return sa&&sb&&sa-a==sb-b&&_wcsnicmp(a,b,static_cast<size_t>(sa-a))==0;
}
const char* module_category(HMODULE h,const wchar_t* own,const wchar_t* system) noexcept {
    if(!h)return "NOT OBSERVED";
    wchar_t path[32768]{};
    DWORD n=GetModuleFileNameW(h,path,std::size(path));
    if(!n||n>=std::size(path))return "LOADED (location unknown)";
    if(same_directory(path,own))return "LOADED (game directory)";
    if(same_directory(path,system))return "LOADED (system)";
    return "LOADED (other)";
}
}
void start(void* module) noexcept {
    // Only called outside DllMain. One fresh session per process.
    Guard g;
    if(attempted)return;
    attempted=true;
    wchar_t path[32768]{};
    DWORD n=GetModuleFileNameW(static_cast<HMODULE>(module),path,std::size(path));
    bool fallback=false;
    if(n&&n<std::size(path)){
        auto slash=std::wcsrchr(path,L'\\');
        if(slash&&append_filename(path,std::size(path),static_cast<DWORD>(slash-path+1)))
            file=open_report(path);
    }
    if(file==INVALID_HANDLE_VALUE){
        fallback=true;
        n=GetTempPathW(std::size(path),path);
        if(append_filename(path,std::size(path),n))file=open_report(path);
    }
    if(file==INVALID_HANDLE_VALUE)return;
    startTime=GetTickCount64();
    log_locked("Metro Moral Tracker Ingame 1.1.4 Crash Diagnostic EN Test 3",false,0);
    log_locked(fallback?"Report location: temporary folder":"Report location: game directory",false,0);
    log_locked("Privacy: fixed checkpoint labels, status codes, relative milliseconds and thread IDs only.",false,0);
    log_locked("DirectInput export reached; DLL attach completed. No logging performed inside DllMain.",false,0);
}
void event(const char* label) noexcept { Guard g; log_locked(label,false,0); }
void result(const char* label,std::uint32_t code) noexcept { Guard g; log_locked(label,true,code); }
void modules(void* module) noexcept {
    // A module name is an indicator only; duplicate basenames may exist.
    wchar_t own[32768]{},system[32768]{};
    DWORD ownLen=GetModuleFileNameW(static_cast<HMODULE>(module),own,std::size(own));
    UINT sysLen=GetSystemDirectoryW(system,std::size(system));
    if(!ownLen||ownLen>=std::size(own))own[0]=0;
    if(!sysLen||sysLen+3>=std::size(system))system[0]=0;
    else { if(system[sysLen-1]!=L'\\')system[sysLen++]=L'\\'; system[sysLen++]=L'_';system[sysLen]=0; }
    struct Module{const wchar_t* name;const char* label;};
    constexpr Module list[]={
        {L"dxgi.dll","dxgi.dll"},{L"d3d11.dll","d3d11.dll"},{L"d3d12.dll","d3d12.dll"},
        {L"winmm.dll","winmm.dll"},{L"xinput1_3.dll","xinput1_3.dll"},{L"light_bg.dll","light_bg.dll"},
        {L"eossdk-win64-shipping.dll","eossdk-win64-shipping.dll"},
        {L"EOSOverlayRenderer-Win64-Shipping.dll","EOSOverlayRenderer-Win64-Shipping.dll"},
        {L"EOSOVH-Win64-Shipping.dll","EOSOVH-Win64-Shipping.dll"},
        {L"steam_api64.dll","steam_api64.dll"},{L"galaxy64.dll","galaxy64.dll"},
        {L"gameoverlayrenderer64.dll","gameoverlayrenderer64.dll"}
    };
    event("Module indicators (one observed module per fixed name; no paths):");
    for(const auto& item:list){
        char message[160]{};
        std::snprintf(message,sizeof(message),"  %s: %s",item.label,
            module_category(GetModuleHandleW(item.name),own,system));
        event(message);
    }
}
}
