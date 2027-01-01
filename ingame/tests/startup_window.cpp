#define WIN32_LEAN_AND_MEAN
#include "startup_window.h"
#include <cassert>
#include <iostream>

static HWND window(int width,int height,DWORD ex=0,HWND owner=nullptr){
    auto w=CreateWindowExW(ex,L"STATIC",L"Startup window test",WS_POPUP,
        0,0,width,height,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(w);
    return w;
}
int main(){
    const auto pid=GetCurrentProcessId();
    auto small=window(64,64), large=window(800,600);
    auto tool=window(1000,800,WS_EX_TOOLWINDOW), owned=window(1200,900,0,large);
    ShowWindow(small,SW_SHOWNOACTIVATE);
    ShowWindow(tool,SW_SHOWNOACTIVATE);
    ShowWindow(owned,SW_SHOWNOACTIVATE);
    assert(!startup_window::eligible(small,pid));
    assert(!startup_window::eligible(large,pid));
    assert(!startup_window::eligible(tool,pid));
    assert(!startup_window::eligible(owned,pid));
    assert(!startup_window::find());
    ShowWindow(large,SW_SHOWNOACTIVATE);
    assert(startup_window::eligible(large,pid));
    assert(!startup_window::eligible(large,pid+1));
    assert(startup_window::find()==large);
    startup_window::Stability stable;
    assert(!stable.observe(large,0));
    assert(!stable.observe(large,999));
    assert(stable.observe(large,1000));
    assert(!stable.observe(nullptr,1001));
    assert(!stable.observe(large,1300));
    assert(!stable.observe(large,2299));
    assert(stable.observe(large,2300));
    assert(!stable.observe(small,2301));
    assert(!stable.observe(large,2302));
    ShowWindow(large,SW_HIDE);
    assert(!startup_window::find());
    DestroyWindow(owned); DestroyWindow(tool); DestroyWindow(large); DestroyWindow(small);
    std::cout<<"Startup gate: hidden, tiny, tool, owned, foreign windows rejected; continuous readiness and reset verified\n";
}
