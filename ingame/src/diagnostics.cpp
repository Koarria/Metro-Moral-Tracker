#define WIN32_LEAN_AND_MEAN
#include "diagnostics.h"
#include <atomic>
#include <cstdio>
#include <cstdarg>
#include <cwchar>
#include <cstring>
#include <iterator>

namespace diag {
namespace {
constexpr wchar_t filename[]=L"MetroMoralTracker-Diagnostic.log";
constexpr DWORD limit=2*1024*1024;
SRWLOCK lock=SRWLOCK_INIT;
HANDLE file=INVALID_HANDLE_VALUE;
DWORD bytes=0;
ULONGLONG started=0;
std::uint64_t salt=0;
std::atomic<std::uint64_t> counters[Count]{};
std::atomic<ULONGLONG> lastPresent{0};
struct Slot { const char* tag=nullptr; std::uint64_t key=0,hash=0; ULONGLONG tick=0; };
Slot slots[128]{};
unsigned nextSlot=0;
struct Guard {
    Guard(){ AcquireSRWLockExclusive(&lock); }
    ~Guard(){ ReleaseSRWLockExclusive(&lock); }
};
void write_line(const char* tag,const char* message,ULONGLONG now) noexcept {
    if(file==INVALID_HANDLE_VALUE || bytes>=limit) return;
    char line[1024]{};
    const int size=snprintf(line,sizeof(line),"[%8llu ms] %-12s %s\r\n",
        static_cast<unsigned long long>(now-started),tag,message);
    if(size<=0 || size>=static_cast<int>(sizeof(line))) return;
    if(bytes+static_cast<DWORD>(size)>limit-80) {
        const char end[]="Log size limit reached; restart game for a fresh log.\r\n";
        DWORD written=0; WriteFile(file,end,sizeof(end)-1,&written,nullptr);
        bytes=limit; return;
    }
    DWORD written=0;
    if(!WriteFile(file,line,static_cast<DWORD>(size),&written,nullptr)) {
        CloseHandle(file); file=INVALID_HANDLE_VALUE; return;
    }
    bytes+=written;
}
std::uint64_t hash_text(const char* s) noexcept {
    std::uint64_t h=14695981039346656037ull;
    for(;*s;++s) { h^=static_cast<unsigned char>(*s); h*=1099511628211ull; }
    return h;
}
HANDLE open_path(wchar_t* path) noexcept {
    return CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
}
DWORD WINAPI pulse(void*) {
    for(;;) { Sleep(2000); heartbeat(); }
}
}
std::uint64_t id(const void* ptr) noexcept {
    if(!ptr) return 0;
    auto x=static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(ptr))^salt;
    x^=x>>30; x*=0xbf58476d1ce4e5b9ull; x^=x>>27; x*=0x94d049bb133111ebull; x^=x>>31;
    return x;
}
void start(HMODULE module,bool worker) noexcept {
    {
        Guard guard;
        if(file!=INVALID_HANDLE_VALUE) return;
        started=GetTickCount64();
        salt=started^reinterpret_cast<std::uintptr_t>(&lock);
        wchar_t path[32768]{};
        DWORD n=GetModuleFileNameW(module,path,32768);
        bool temp=false;
        if(n && n<32768) {
            auto* p=wcsrchr(path,L'\\');
            if(p && static_cast<size_t>(p-path)+1+std::size(filename)<std::size(path)) {
                wcscpy_s(p+1,std::size(path)-static_cast<size_t>(p+1-path),filename);
                file=open_path(path);
            }
        }
        if(file==INVALID_HANDLE_VALUE) {
            n=GetTempPathW(32768,path);
            if(n && n+std::size(filename)<std::size(path)) {
                wcscat_s(path,filename);
                file=open_path(path); temp=true;
            }
        }
        if(file==INVALID_HANDLE_VALUE) return;
        write_line("START","Metro Moral Tracker 1.4.1 DE diagnostic",started);
        write_line("START",temp?"location=TEMP":"location=DLL directory",started);
    }
    if(worker) {
        HANDLE t=CreateThread(nullptr,0,pulse,nullptr,0,nullptr);
        if(t) CloseHandle(t);
        else event("Heartbeat thread creation failed error=%lu",GetLastError());
    }
}
void event(const char* fmt,...) noexcept {
    Guard guard;
    if(file==INVALID_HANDLE_VALUE || bytes>=limit) return;
    char message[768]{};
    va_list args; va_start(args,fmt); vsnprintf(message,sizeof(message),fmt,args); va_end(args);
    write_line("EVENT",message,GetTickCount64());
}
void note(const char* tag,std::uint64_t key,const char* fmt,...) noexcept {
    Guard guard;
    if(file==INVALID_HANDLE_VALUE || bytes>=limit) return;
    char message[768]{};
    va_list args; va_start(args,fmt); vsnprintf(message,sizeof(message),fmt,args); va_end(args);
    auto hash=hash_text(message); auto now=GetTickCount64();
    Slot* slot=nullptr;
    for(auto& s:slots) if(s.tag && s.key==key && std::strcmp(s.tag,tag)==0) { slot=&s; break; }
    if(slot && slot->hash==hash && now-slot->tick<2000) return;
    if(!slot) { slot=&slots[nextSlot++%std::size(slots)]; }
    *slot={tag,key,hash,now};
    write_line(tag,message,now);
}
void count(Counter c) noexcept {
    counters[c].fetch_add(1,std::memory_order_relaxed);
    if(c==Present || c==Present1) lastPresent.store(GetTickCount64(),std::memory_order_relaxed);
}
void heartbeat() noexcept {
    const auto now=GetTickCount64(),last=lastPresent.load(std::memory_order_relaxed);
    HWND fg=GetForegroundWindow(); DWORD owner=0; GetWindowThreadProcessId(fg,&owner);
    RECT client{}; const bool own=owner==GetCurrentProcessId();
    if(own) GetClientRect(fg,&client);
    note("HEARTBEAT",0,"Present=%llu Present1=%llu drawn=%llu hidden=%llu skipped=%llu errors=%llu since_last_present_ms=%lld game_foreground=%d foreground_id=%llx client=%ldx%ld",
        counters[Present].load(),counters[Present1].load(),counters[Drawn].load(),
        counters[Hidden].load(),counters[Skipped].load(),counters[Errors].load(),
        last?static_cast<long long>(now-last):-1ll,own?1:0,
        static_cast<unsigned long long>(own?id(fg):0),client.right-client.left,client.bottom-client.top);
}
#ifdef METRO_RENDERER_TEST
void finish_test() noexcept { Guard guard; if(file!=INVALID_HANDLE_VALUE){ CloseHandle(file);file=INVALID_HANDLE_VALUE; } }
#endif
}
