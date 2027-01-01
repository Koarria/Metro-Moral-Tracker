#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// Synthetic process fixture only, not packaged or part of the game.
int wmain(int argc,wchar_t** argv){
    if(argc!=3)return 1;
    HANDLE ready=OpenEventW(EVENT_MODIFY_STATE,FALSE,argv[1]);
    HANDLE stop=OpenEventW(SYNCHRONIZE,FALSE,argv[2]);
    if(!ready||!stop){if(ready)CloseHandle(ready);if(stop)CloseHandle(stop);return 2;}
    SetEvent(ready);
    const auto status=WaitForSingleObject(stop,40000);
    CloseHandle(ready);CloseHandle(stop);
    return status==WAIT_OBJECT_0?0:3;
}
