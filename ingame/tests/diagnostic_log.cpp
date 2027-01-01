#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "diagnostic.h"
#include <cassert>
#include <cwchar>
#include <iterator>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

static std::wstring exe_path(){
    wchar_t exe[32768]{};
    const DWORD n=GetModuleFileNameW(nullptr,exe,std::size(exe));
    assert(n&&n<std::size(exe));
    return std::wstring(exe,n);
}
static std::wstring report_path(){
    auto exe=exe_path();
    exe.resize(exe.find_last_of(L"\\")+1);
    return exe+L"MetroMoralTracker-Diagnostic.txt";
}
static std::string read_report(){
    HANDLE f=CreateFileW(report_path().c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                          nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(f!=INVALID_HANDLE_VALUE);
    LARGE_INTEGER size{};
    assert(GetFileSizeEx(f,&size)&&size.QuadPart>0&&size.QuadPart<1024*1024);
    std::string data(static_cast<size_t>(size.QuadPart),'\0');
    DWORD got=0;
    assert(ReadFile(f,data.data(),static_cast<DWORD>(data.size()),&got,nullptr)&&got==data.size());
    CloseHandle(f);
    return data;
}
static size_t count(const std::string& data,const std::string& token){
    size_t result=0,p=0;
    while((p=data.find(token,p))!=std::string::npos){++result;p+=token.size();}
    return result;
}
int wmain(int argc,wchar_t** argv){
    if(argc==2&&std::wcscmp(argv[1],L"--abrupt-child")==0){
        diagnostic::start(GetModuleHandleW(nullptr));
        DIAG("Child: checkpoint before abrupt process termination");
        DIAG_CODE("Child: simulated status",0x80004005u);
        TerminateProcess(GetCurrentProcess(),43);
        return 99;
    }
    assert(argc==1);
    auto exe=exe_path();
    std::wstring cmd=L"\""+exe+L"\" --abrupt-child";
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    assert(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi));
    assert(WaitForSingleObject(pi.hProcess,30000)==WAIT_OBJECT_0);
    DWORD rc=0;assert(GetExitCodeProcess(pi.hProcess,&rc)&&rc==43);
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    const auto abrupt=read_report();
    assert(abrupt.find("Child: checkpoint before abrupt process termination")!=std::string::npos);
    assert(abrupt.find("Child: simulated status | code=0x80004005")!=std::string::npos);
    // New session replaces previous report; all records readable while writer
    // remains open; repeated start in the same process does not truncate.
    diagnostic::start(GetModuleHandleW(nullptr));
    DIAG("Parent: checkpoint");
    diagnostic::start(GetModuleHandleW(nullptr));
    DIAG_CODE("Parent: simulated status",0x887A0005u);
    std::vector<std::thread> threads;
    for(int i=0;i<4;++i)threads.emplace_back([]{
        for(int j=0;j<10;++j){
            DIAG("Concurrent checkpoint");
            DIAG_FIRST("Once-only checkpoint");
            DIAG_LIMIT("Limited checkpoint",3);
        }
    });
    for(auto& t:threads)t.join();
    diagnostic::modules(GetModuleHandleW(nullptr));
    const auto data=read_report();
    assert(data.find("Metro Moral Tracker Ingame 1.1.4 Crash Diagnostic EN Test 2")!=std::string::npos);
    assert(data.find("Child:")==std::string::npos);
    assert(count(data,"Parent: checkpoint")==1);
    assert(data.find("Parent: simulated status | code=0x887A0005")!=std::string::npos);
    assert(count(data,"Concurrent checkpoint")==40);
    assert(count(data,"Once-only checkpoint")==1);
    assert(count(data,"Limited checkpoint")==3);
    assert(data.find("Module indicators")!=std::string::npos);
    assert(data.find(":\\")==std::string::npos);
    assert(data.find("game directory")!=std::string::npos);
    unsigned sequence=0;
    for(size_t p=0;p<data.size();){
        assert(data[p]=='[');
        const auto n=std::stoul(data.substr(p+1,4));
        assert(n==++sequence);
        const auto end=data.find("\r\n",p);
        assert(end!=std::string::npos);
        p=end+2;
    }
    std::cout<<"Diagnostic report: durable after abrupt process termination, fresh sessions, concurrent writes, codes, privacy and bounded records passed\n";
}
