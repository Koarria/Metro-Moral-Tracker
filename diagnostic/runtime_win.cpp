#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>
#include <sstream>
#include "graphics_core.h"
#include "runtime_win.h"
#include "win_io.h"
#include "../ingame/src/game_identity.h"

namespace metrodiag {
namespace {
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    ~Handle(){if(value&&value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    bool valid()const{return value&&value!=INVALID_HANDLE_VALUE;}
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
    explicit Handle(HANDLE h):value(h){}
};
DWORD find_game(){
    Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
    if(!snap.valid())throw std::runtime_error("Cannot list running programs. Please try again.");
    PROCESSENTRY32W e{};e.dwSize=sizeof(e);
    if(!Process32FirstW(snap.value,&e))throw std::runtime_error("Cannot list running programs. Please try again.");
    std::vector<DWORD> found;
    do{
        if(game_identity::supported_name(e.szExeFile))found.push_back(e.th32ProcessID);
        e.dwSize=sizeof(e);
    }while(Process32NextW(snap.value,&e));
    if(found.empty())throw std::runtime_error("Metro: Last Light Redux is not running. Start the game, load a campaign checkpoint and leave it running.");
    if(found.size()!=1)throw std::runtime_error("More than one metro.exe is running. Please close extra game instances and leave only Last Light Redux running.");
    return found[0];
}
std::wstring executable_path(HANDLE h){
    std::wstring path(32768,L'\0');DWORD len=static_cast<DWORD>(path.size());
    if(!QueryFullProcessImageNameW(h,0,path.data(),&len)||!len)
        throw std::runtime_error("Cannot identify the game's executable. Please restart the game and retry.");
    path.resize(len);
    if(!game_identity::supported_name(path))
        throw std::runtime_error("The running process is not named metro.exe. Please use Last Light Redux.");
    return path;
}
std::pair<Address,std::uint32_t> main_module(DWORD pid){
    for(int attempt=0;attempt<5;++attempt){
        Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid));
        if(!snap.valid()){
            if(GetLastError()==ERROR_BAD_LENGTH){Sleep(50);continue;}
            break;
        }
        MODULEENTRY32W e{};e.dwSize=sizeof(e);
        if(Module32FirstW(snap.value,&e)&&game_identity::supported_name(e.szModule)&&e.modBaseAddr&&e.modBaseSize)
            return {reinterpret_cast<Address>(e.modBaseAddr),e.modBaseSize};
        Sleep(50);
    }
    throw std::runtime_error("Cannot identify the running game's main executable module. Load a campaign checkpoint and try again.");
}
bool readable_page(DWORD prot){
    if(prot&(PAGE_GUARD|PAGE_NOACCESS))return false;
    switch(prot&0xffu){
        case PAGE_READONLY: case PAGE_READWRITE: case PAGE_WRITECOPY:
        case PAGE_EXECUTE_READ: case PAGE_EXECUTE_READWRITE: case PAGE_EXECUTE_WRITECOPY:return true;
        default:return false;
    }
}
bool read_remote(HANDLE h,Address at,void* out,std::size_t n){
    if(!n||at<0x10000||at>=0x0000800000000000ull||n>0x0000800000000000ull-at)return false;
    // Do not touch guard/no-access pages or attempt to change page permissions.
    for(Address p=at;p<at+n;){
        MEMORY_BASIC_INFORMATION info{};
        if(VirtualQueryEx(h,reinterpret_cast<LPCVOID>(p),&info,sizeof(info))!=sizeof(info)||
           info.State!=MEM_COMMIT||!readable_page(info.Protect))return false;
        const auto start=reinterpret_cast<Address>(info.BaseAddress);
        if(start>p||info.RegionSize>0x0000800000000000ull-start)return false;
        const auto end=start+info.RegionSize;
        if(end<=p)return false;
        p=std::min<Address>(at+n,end);
    }
    SIZE_T got=0;
    return ReadProcessMemory(h,reinterpret_cast<LPCVOID>(at),out,n,&got)&&got==n;
}
std::string loaded_graphics(DWORD pid,const Reader& f){
    std::ostringstream s;
    s<<"\n=== LOADED GRAPHICS / PLATFORM API INDICATORS ===\n";
    Handle snap(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid));
    MODULEENTRY32W e{};e.dwSize=sizeof(e);
    if(!snap.valid()||!Module32FirstW(snap.value,&e)){s<<"Could not enumerate loaded modules.\n";return s.str();}
    const std::vector<std::pair<std::wstring,std::vector<std::string>>> allow{
        {L"dinput8.dll",{"DirectInput8Create"}},
        {L"dxgi.dll",{"CreateDXGIFactory","CreateDXGIFactory1","CreateDXGIFactory2"}},
        {L"d3d11.dll",{"D3D11CreateDevice","D3D11CreateDeviceAndSwapChain"}},
        {L"d3d12.dll",{"D3D12CreateDevice"}},
        {L"d3d9.dll",{"Direct3DCreate9","Direct3DCreate9Ex"}},
        {L"vulkan-1.dll",{"vkGetInstanceProcAddr"}},
        {L"steam_api64.dll",{}},{L"galaxy64.dll",{}},{L"eossdk-win64-shipping.dll",{}}
    };
    std::vector<unsigned> seen(allow.size());
    wchar_t system[MAX_PATH]{};
    const auto n=GetSystemDirectoryW(system,MAX_PATH);
    const std::wstring sys=n&&n<MAX_PATH?std::wstring(system,n)+L"\\":std::wstring{};
    do{
        std::wstring name(e.szModule);
        for(auto& c:name)if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
        for(std::size_t i=0;i<allow.size();++i)if(name==allow[i].first){
            if(seen[i]++>=4)continue;
            s<<"  "<<std::string(name.begin(),name.end())<<": LOADED";
            if(name==L"dinput8.dll"){
                const std::wstring path(e.szExePath);
                const bool is_system=!sys.empty()&&path.size()>=sys.size()&&
                    CompareStringOrdinal(path.data(),static_cast<int>(sys.size()),sys.data(),static_cast<int>(sys.size()),TRUE)==CSTR_EQUAL;
                s<<" (location category: "<<(sys.empty()?"unknown":(is_system?"system":"non-system"))<<")";
            }
            s<<"\n";
            for(const auto& p:probe_exports(reinterpret_cast<Address>(e.modBaseAddr),e.modBaseSize,f,allow[i].second))
                s<<"    "<<p.name<<": "<<export_status(p.status)<<"\n";
        }
        e.dwSize=sizeof(e);
    }while(Module32NextW(snap.value,&e));
    for(std::size_t i=0;i<allow.size();++i)if(!seen[i])s<<"  "<<std::string(allow[i].first.begin(),allow[i].first.end())<<": NOT OBSERVED\n";
    s<<"Loaded libraries and named exports are indicators only; active rendering, swap-chain behavior and overlay hooks were not tested. No module paths were reported.\n";
    return s.str();
}
}
std::string diagnose_running_game(){
    const auto pid=find_game();
    // Deliberately request only query and VM-read access. No elevation, write, handle duplication or remote execution.
    Handle proc(OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,pid));
    if(!proc.valid())throw std::runtime_error("Windows did not allow read-only access to the game. Run the game and tool normally under the same Windows account. Do not disable your security protections.");
    const auto path=executable_path(proc.value);
    const auto [base,size]=main_module(pid);
    const auto data=read_game_file(path);
    const auto hash=sha256_bytes(data);
    const auto disk=analyze(data);
    const Reader read=[&](Address at,void* out,std::size_t n){return read_remote(proc.value,at,out,n);};
    auto runtime=analyze_runtime(disk,base,size,read,[]{Sleep(200);});
    DWORD exit_code=0;
    if(!GetExitCodeProcess(proc.value,&exit_code)||exit_code!=STILL_ACTIVE)
        throw std::runtime_error("The game stopped during diagnosis. Start it again and load a checkpoint before retrying.");
    return report(data,hash,disk)+runtime_report(runtime)+loaded_graphics(pid,read);
}
}
