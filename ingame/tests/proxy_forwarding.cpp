#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <cassert>
#include <cwchar>
#include <iostream>

using CreateFn=HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);
int wmain(int argc,wchar_t** argv){
    assert(argc==2);
    wchar_t systemPath[MAX_PATH]{};
    const auto len=GetSystemDirectoryW(systemPath,MAX_PATH);
    assert(len&&len<MAX_PATH-13);
    wcscat_s(systemPath,L"\\dinput8.dll");
    HMODULE system=LoadLibraryW(systemPath);
    HMODULE proxy=LoadLibraryW(argv[1]);
    assert(system&&proxy&&system!=proxy);
    const auto systemCreate=reinterpret_cast<CreateFn>(GetProcAddress(system,"DirectInput8Create"));
    const auto proxyCreate=reinterpret_cast<CreateFn>(GetProcAddress(proxy,"DirectInput8Create"));
    assert(systemCreate&&proxyCreate);
    // Unknown interface: compare the original error handling without requiring
    // input devices or a running game. Proxy must remain unloadable in this host.
    const GUID unknown{};
    LPVOID a=nullptr,b=nullptr;
    auto h=GetModuleHandleW(nullptr);
    HRESULT expect=systemCreate(h,0x0800,unknown,&a,nullptr);
    HRESULT actual=proxyCreate(h,0x0800,unknown,&b,nullptr);
    assert(FAILED(expect)&&expect==actual&&a==nullptr&&b==nullptr);
    // Also test valid real object creation through the actual packaged proxy.
    IDirectInput8W* input=nullptr;
    auto created=proxyCreate(h,0x0800,IID_IDirectInput8W,reinterpret_cast<void**>(&input),nullptr);
    assert(SUCCEEDED(created)&&input);
    input->Release();
    assert(FreeLibrary(proxy));
    assert(!GetModuleHandleW(argv[1]));
    FreeLibrary(system);
    std::cout<<"System DirectInput forwarding and unsupported-host unload verified\n";
}
