#pragma once
#include <windows.h>
#include <cstdint>

namespace startup_window {
// No window titles, class names or handles leave the process.
inline bool eligible(HWND w,DWORD pid) noexcept {
    DWORD owner=0;
    GetWindowThreadProcessId(w,&owner);
    if(owner!=pid || !IsWindowVisible(w) || IsIconic(w) ||
       GetWindow(w,GW_OWNER) || (GetWindowLongPtrW(w,GWL_EXSTYLE)&WS_EX_TOOLWINDOW)) return false;
    RECT rect{};
    return GetClientRect(w,&rect) && rect.right-rect.left>=260 && rect.bottom-rect.top>=220;
}
struct Search { DWORD pid; HWND window=nullptr; std::uint64_t area=0; };
inline BOOL CALLBACK visit(HWND w,LPARAM data) noexcept {
    auto& s=*reinterpret_cast<Search*>(data);
    if(!eligible(w,s.pid))return TRUE;
    RECT r{};
    if(!GetClientRect(w,&r))return TRUE;
    const auto area=static_cast<std::uint64_t>(r.right-r.left)*static_cast<std::uint64_t>(r.bottom-r.top);
    if(area>s.area){s.window=w;s.area=area;}
    return TRUE;
}
inline HWND find() noexcept {
    Search s{GetCurrentProcessId()};
    EnumWindows(&visit,reinterpret_cast<LPARAM>(&s));
    return s.window;
}
// Require continuous observations of the same eligible window for at least 1s.
// Losing the window or the live-code guard resets the timer.
struct Stability {
    HWND previous=nullptr;
    ULONGLONG since=0;
    bool observe(HWND current,ULONGLONG now) noexcept {
        if(!current || current!=previous){previous=current;since=now;return false;}
        return now-since>=1000;
    }
};
}
