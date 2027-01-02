#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <wrl/client.h>
#include <cassert>
#include <atomic>
#include <future>
#include <iostream>
#include <thread>
#include <stdexcept>
#include "input_forwarding.h"
using namespace input_forwarding;
using Microsoft::WRL::ComPtr;

static BOOL CALLBACK enumA(LPCDIDEVICEINSTANCEA,LPVOID){return DIENUM_CONTINUE;}
static BOOL CALLBACK enumW(LPCDIDEVICEINSTANCEW,LPVOID){return DIENUM_CONTINUE;}

template<class Interface,class Device,class Callback>
void verify_initialized(Interface* object,Callback callback){
    assert(object);
    assert(SUCCEEDED(object->EnumDevices(DI8DEVCLASS_ALL,callback,nullptr,DIEDFL_ATTACHEDONLY)));
    // Not all CI runners expose physical keyboards/mice. If present, verify
    // real device interfaces as well, without acquiring any input.
    for(const auto* id:{&GUID_SysKeyboard,&GUID_SysMouse}){
        ComPtr<Device> device;
        const auto hr=object->CreateDevice(*id,device.GetAddressOf(),nullptr);
        if(SUCCEEDED(hr)){
            assert(device);
            DIDEVCAPS caps{};caps.dwSize=sizeof(caps);
            assert(SUCCEEDED(device->GetCapabilities(&caps)));
        }
    }
}

static HRESULT WINAPI failing_factory(REFCLSID,REFIID,LPVOID* out){
    *out=nullptr;return E_FAIL;
}
int main(){
    const auto h=GetModuleHandleW(nullptr);
    SystemInput sys;
    sys.resolve(h);
    assert(sys.module&&sys.original&&sys.factory&&sys.route()==Route::primary);

    // Real Windows interfaces, not dummy pointers. Compare the normal API
    // and the independent class-factory route without initializing COM.
    ComPtr<IDirectInput8W> normalW,altW;
    ComPtr<IDirectInput8A> normalA,altA;
    assert(SUCCEEDED(sys.original(h,0x0800,IID_IDirectInput8W,reinterpret_cast<void**>(normalW.GetAddressOf()),nullptr)));
    assert(SUCCEEDED(sys.alternate(h,0x0800,IID_IDirectInput8W,reinterpret_cast<void**>(altW.GetAddressOf()),nullptr)));
    assert(SUCCEEDED(sys.original(h,0x0800,IID_IDirectInput8A,reinterpret_cast<void**>(normalA.GetAddressOf()),nullptr)));
    assert(SUCCEEDED(sys.alternate(h,0x0800,IID_IDirectInput8A,reinterpret_cast<void**>(altA.GetAddressOf()),nullptr)));
    verify_initialized<IDirectInput8W,IDirectInputDevice8W>(normalW.Get(),enumW);
    verify_initialized<IDirectInput8W,IDirectInputDevice8W>(altW.Get(),enumW);
    verify_initialized<IDirectInput8A,IDirectInputDevice8A>(normalA.Get(),enumA);
    verify_initialized<IDirectInput8A,IDirectInputDevice8A>(altA.Get(),enumA);
    auto invalid=static_cast<void*>(normalW.Get());
    assert(FAILED(sys.alternate(h,0x0700,IID_IDirectInput8W,&invalid,nullptr))&&invalid==nullptr);
    const GUID unknown{};
    assert(sys.alternate(h,0x0800,unknown,&invalid,nullptr)==E_NOINTERFACE&&invalid==nullptr);
    assert(sys.alternate(h,0x0800,IID_IDirectInput8W,nullptr,nullptr)==E_POINTER);
    assert(sys.alternate(h,0x0800,IID_IDirectInput8W,&invalid,normalW.Get())==CLASS_E_NOAGGREGATION&&invalid==nullptr);
    SystemInput failure;failure.factory=&failing_factory;
    assert(failure.alternate(h,0x0800,IID_IDirectInput8W,&invalid,nullptr)==E_FAIL&&invalid==nullptr);

    // Reproduce the reported same-thread recursive callback. The real
    // alternative returns an initialized interface through the inner call.
    unsigned resolves=0,primaryCalls=0,alternateCalls=0;
    ComPtr<IDirectInput8W> nested;
    auto resolve=[&]{++resolves;return Route::primary;};
    auto alternate=[&]{++alternateCalls;return sys.alternate(h,0x0800,IID_IDirectInput8W,
                                reinterpret_cast<void**>(nested.GetAddressOf()),nullptr);};
    auto unexpectedPrimary=[]()->HRESULT{assert(false);return E_FAIL;};
    auto primary=[&]{++primaryCalls;assert(stage==Stage::primary);
        return dispatch(resolve,unexpectedPrimary,alternate);};
    assert(dispatch(resolve,primary,alternate)==DI_OK);
    assert(resolves==1&&primaryCalls==1&&alternateCalls==1&&stage==Stage::idle);
    verify_initialized<IDirectInput8W,IDirectInputDevice8W>(nested.Get(),enumW);

    // If even the alternate route reenters, it must return a real failure,
    // not recur indefinitely or fabricate an input interface.
    auto unexpectedAlternate=[]()->HRESULT{assert(false);return E_FAIL;};
    auto endlessAlternate=[&]{assert(stage==Stage::alternate);
        return dispatch(resolve,unexpectedPrimary,unexpectedAlternate);};
    auto recursivePrimary=[&]{return dispatch(resolve,unexpectedPrimary,endlessAlternate);};
    assert(dispatch(resolve,recursivePrimary,endlessAlternate)==E_UNEXPECTED&&stage==Stage::idle);
    // Reentry during once_flag/module resolution is likewise blocked.
    auto recursiveResolve=[&]{
        assert(dispatch(resolve,unexpectedPrimary,unexpectedAlternate)==E_UNEXPECTED);
        return Route::unavailable;
    };
    assert(dispatch(recursiveResolve,unexpectedPrimary,unexpectedAlternate)==HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND));
    // Primary error must be preserved, not silently retried by another API.
    assert(dispatch(resolve,[]{return E_INVALIDARG;},unexpectedAlternate)==E_INVALIDARG);
    assert(dispatch([]{return Route::alternate;},unexpectedPrimary,[]{return S_OK;})==S_OK);
    assert(stage==Stage::idle);
    try {
        dispatch(resolve,[]()->HRESULT{throw std::runtime_error("controlled exception");},unexpectedAlternate);
        assert(false);
    }catch(const std::runtime_error&){assert(stage==Stage::idle);}
    // A normal simultaneous call on another thread is not recursion.
    std::promise<void> entered,leave;
    auto enteredFuture=entered.get_future(),leaveFuture=leave.get_future();
    std::thread worker([&]{
        assert(dispatch([]{return Route::primary;},[&]{
            entered.set_value();leaveFuture.wait();return S_OK;
        },unexpectedAlternate)==S_OK);
    });
    enteredFuture.wait();
    assert(dispatch([]{return Route::primary;},[]{return S_OK;},unexpectedAlternate)==S_OK);
    leave.set_value();worker.join();

    // Reject the loader itself being offered as the system module.
    SystemInput rejected;rejected.resolve(sys.module);
    assert(!rejected.module&&!rejected.original&&!rejected.factory);
    std::cout<<"Real Windows ANSI/Unicode DirectInput objects and enumeration, recursive fallback, repeated reentry, early-resolution guard, genuine error propagation and concurrent calls verified\n";
}
