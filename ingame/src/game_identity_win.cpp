#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <vector>
#include "game_identity.h"

namespace game_identity {
namespace {
struct File {
    HANDLE value=INVALID_HANDLE_VALUE;
    ~File(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};
struct Algorithm {
    BCRYPT_ALG_HANDLE value=nullptr;
    ~Algorithm(){if(value)BCryptCloseAlgorithmProvider(value,0);}
};
struct Hash {
    BCRYPT_HASH_HANDLE value=nullptr;
    ~Hash(){if(value)BCryptDestroyHash(value);}
};
bool verify() {
    wchar_t path[32768]{};
    const DWORD n=GetModuleFileNameW(nullptr,path,32768);
    if(!n||n>=32768||!supported_name({path,n}))return false;
    File f{CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL,nullptr)};
    if(f.value==INVALID_HANDLE_VALUE)return false;
    Algorithm alg;
    if(BCryptOpenAlgorithmProvider(&alg.value,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    DWORD size=0,got=0;
    if(BCryptGetProperty(alg.value,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),
         sizeof(size),&got,0)<0||got!=sizeof(size)||!size)return false;
    std::vector<unsigned char> obj(size);
    Hash hash;
    if(BCryptCreateHash(alg.value,&hash.value,obj.data(),size,nullptr,0,0)<0)return false;
    std::array<unsigned char,65536> buf{};
    for(;;){
        DWORD bytes=0;
        if(!ReadFile(f.value,buf.data(),static_cast<DWORD>(buf.size()),&bytes,nullptr))return false;
        if(!bytes)break;
        if(BCryptHashData(hash.value,buf.data(),bytes,0)<0)return false;
    }
    std::array<unsigned char,32> digest{};
    if(BCryptFinishHash(hash.value,digest.data(),static_cast<ULONG>(digest.size()),0)<0)return false;
    std::array<char,64> hex{};
    constexpr char digits[]="0123456789abcdef";
    for(std::size_t i=0;i<digest.size();++i){
        hex[2*i]=digits[digest[i]>>4];hex[2*i+1]=digits[digest[i]&15];
    }
    return authorized({path,n},{hex.data(),hex.size()});
}
}
bool process_name_supported() noexcept {
    wchar_t path[32768]{};
    const DWORD n=GetModuleFileNameW(nullptr,path,32768);
    return n&&n<32768&&supported_name({path,n});
}
bool current_process_supported() noexcept {
    // All consumers share one immutable check of the executable on disk.
    static const bool result=[]() noexcept {try{return verify();}catch(...){return false;}}();
    return result;
}
}
