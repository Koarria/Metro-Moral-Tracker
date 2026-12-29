#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include "tracker_win.h"
#include "tasks.h"
#include "diagnostics.h"
#include <mutex>
#include <optional>
#include <cstring>

namespace {
struct Shared {std::mutex mutex;tracker::View view;};
Shared& shared(){static auto* p=new Shared;return *p;}
void publish(tracker::View v){auto& s=shared();std::lock_guard<std::mutex> g(s.mutex);s.view=std::move(v);}
struct ProcessMemory : tracker::Memory{
    bool read(tracker::Addr a,void* out,std::size_t n) override{
        SIZE_T actual=0;
        return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(a),out,n,&actual)&&actual==n;
    }
};
bool supported_exe(){
    wchar_t path[32768]{};DWORD len=GetModuleFileNameW(nullptr,path,32768);
    if(!len||len>=32768)return false;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                          FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
    DWORD size=0,got=0;std::vector<UCHAR> object;
    UCHAR digest[32]{};
    bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0&&
        BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof size,&got,0)>=0&&
        got==sizeof size&&size>0&&size<1024*1024;
    if(ok){
        object.resize(size);
        ok=BCryptCreateHash(alg,&hash,object.data(),size,nullptr,0,0)>=0;
    }
    UCHAR buffer[65536]{};
    while(ok){
        DWORD n=0;if(!ReadFile(f,buffer,sizeof buffer,&n,nullptr)){ok=false;break;}
        if(!n)break;
        ok=BCryptHashData(hash,buffer,n,0)>=0;
    }
    if(ok)ok=BCryptFinishHash(hash,digest,sizeof digest,0)>=0;
    if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);CloseHandle(f);
    if(!ok)return false;
    char hex[65]{};const char* digits="0123456789abcdef";
    for(unsigned i=0;i<32;++i){hex[2*i]=digits[digest[i]>>4];hex[2*i+1]=digits[digest[i]&15];}
    return std::strcmp(hex,"4cd2d25479ff0b574e89bcb0351f73028bf3a232762423a5a24a5b206170f572")==0;
}
DWORD WINAPI worker(void*){
    try{
        if(!supported_exe()){
            tracker::View v;v.state=tracker::State::incompatible;publish(v);
            diagnostic("M03: Spielversion nicht unterstützt.");return 0;
        }
        diagnostic("M03: unterstützte Spielversion erkannt (nur lesender Zugriff).");
        ProcessMemory mem;auto base=reinterpret_cast<tracker::Addr>(GetModuleHandleW(nullptr));
        std::optional<tracker::Snapshot> last,shown;
        tracker::TaskReader tasks;
        std::string level;tracker::Addr player=0;ULONGLONG since=0;
        for(;;){
            tracker::Snapshot stable;bool ready=false;
            last.reset();
            for(int i=0;i<4;++i){
                tracker::Snapshot s;
                if(tracker::capture(mem,base,s)){
                    if(last&&*last==s){stable=std::move(s);ready=true;break;}
                    last=std::move(s);
                }else last.reset();
                Sleep(150);
            }
            if(!ready){publish({});level.clear();player=0;shown.reset();tasks.reset();}
            else{
                if(level!=stable.level||player!=stable.player){
                    level=stable.level;player=stable.player;since=GetTickCount64();shown.reset();tasks.reset();
                }
                if(GetTickCount64()-since>=2500){
                    auto view=tracker::model(stable);
                    if(view.score_ready&&!tracker::tasks_for(view.level).empty()){
                        // Publish the point ledger immediately when it changes. The
                        // optional graph read cannot suppress the verified signed total.
                        if(!shown||!(*shown==stable))publish(view);
                        try{
                            auto marks=tasks.update(mem,base,stable,GetTickCount64());
                            // A reload during graph inspection invalidates attribution.
                            tracker::Snapshot after;
                            if(tracker::capture(mem,base,after)&&after==stable){
                                view.tasks=std::move(marks);
                                if(view.tasks.counter_verified&&view.estimated){
                                    view.estimated=false;
                                    if(view.score>=view.threshold)view.goal="Ziel aktuell erreicht · "+std::to_string(view.score-view.threshold)+" Reserve";
                                }
                            }else {tasks.reset();publish({});shown.reset();Sleep(150);continue;}
                        }catch(...){tasks.reset();}
                    }else tasks.reset();
                    shown=stable;
                    publish(std::move(view));
                }else publish({});
            }
            Sleep(550);
        }
    }catch(...){try{publish({});}catch(...){}diagnostic("M03: Moral-Leser beendet.");}
    return 0;
}
}
tracker::View tracker_view(){auto& s=shared();std::lock_guard<std::mutex> g(s.mutex);return s.view;}
void tracker_start() noexcept{
    HANDLE t=CreateThread(nullptr,0,worker,nullptr,0,nullptr);
    if(t)CloseHandle(t);
}
#ifdef METRO_RENDERER_TEST
void tracker_test_view(const tracker::View& v){publish(v);}
#endif
