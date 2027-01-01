#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "runtime_win.h"
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
struct Handle{
    HANDLE h=nullptr;
    ~Handle(){if(h)CloseHandle(h);}
};
void check(bool v,const char* reason){if(!v)throw std::runtime_error(reason);}
}
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 2;
    const auto prefix=L"Local\\MetroDiagFixture_"+std::to_wstring(GetCurrentProcessId());
    const auto ready_name=prefix+L"_ready",stop_name=prefix+L"_stop";
    Handle ready{CreateEventW(nullptr,TRUE,FALSE,ready_name.c_str())},stop{CreateEventW(nullptr,TRUE,FALSE,stop_name.c_str())};
    if(!ready.h||!stop.h)return 3;
    std::wstring command=L"\""+std::wstring(argv[1])+L"\" "+ready_name+L" "+stop_name;
    STARTUPINFOW startup{};startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    if(!CreateProcessW(argv[1],command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&process))return 4;
    Handle child{process.hProcess},thread{process.hThread};
    int result=0;
    try{
        check(WaitForSingleObject(ready.h,10000)==WAIT_OBJECT_0,"fixture failed to start");
        const auto report=metrodiag::diagnose_running_game();
        check(report.find("Loaded module headers match disk: YES")!=std::string::npos,"live module not recognized");
        check(report.find("Matches tested Steam executable: NO")!=std::string::npos,"fixture misidentified as game");
        check(report.find("stable two samples=YES")==std::string::npos,"fixture misidentified compatible");
        check(report.find("=== LOADED GRAPHICS / PLATFORM API INDICATORS ===")!=std::string::npos,"graphics indicator block missing");
        check(report.find("No process memory was modified.")!=std::string::npos,"missing privacy notice");
        std::cout<<"Windows read-only process identification, file hash, PE header and live code read verified with synthetic fixture.\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";result=1;}
    SetEvent(stop.h);
    if(WaitForSingleObject(child.h,10000)!=WAIT_OBJECT_0){std::cerr<<"Fixture could not stop.\n";return 5;}
    return result;
}
