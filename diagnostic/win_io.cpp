#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <algorithm>
#include <stdexcept>
#include "win_io.h"

namespace metrodiag {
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
}
Bytes read_game_file(const std::wstring& path) {
    // Existing file, read access only; no executable mapping or loading.
    File f{CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                      FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr)};
    if (f.value==INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot open the game executable for read-only inspection. Check that the game is still running and the file is readable.");
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(f.value,&size) || size.QuadPart<=0 ||
        static_cast<unsigned long long>(size.QuadPart)>max_file_size)
        throw std::runtime_error("Invalid file size (maximum 128 MB). Select the original metro.exe.");
    Bytes data(static_cast<std::size_t>(size.QuadPart));
    std::size_t done=0;
    while (done<data.size()) {
        DWORD got=0;
        const DWORD want=static_cast<DWORD>(std::min<std::size_t>(data.size()-done,65536));
        if (!ReadFile(f.value,data.data()+done,want,&got,nullptr) || !got)
            throw std::runtime_error("Could not read the entire file.");
        done+=got;
    }
    return data;
}
std::string sha256_bytes(const Bytes& data) {
    Algorithm alg;
    if (BCryptOpenAlgorithmProvider(&alg.value,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)
        throw std::runtime_error("Windows SHA-256 provider unavailable.");
    DWORD size=0,got=0;
    if (BCryptGetProperty(alg.value,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&size),sizeof(size),&got,0)<0 ||
        got!=sizeof(size) || !size || size>1024*1024)
        throw std::runtime_error("Could not initialize SHA-256.");
    Bytes object(size); Hash h;
    if (BCryptCreateHash(alg.value,&h.value,object.data(),size,nullptr,0,0)<0)
        throw std::runtime_error("Could not create SHA-256 hash.");
    std::size_t done=0;
    while (done<data.size()) {
        const ULONG n=static_cast<ULONG>(std::min<std::size_t>(data.size()-done,65536));
        if (BCryptHashData(h.value,const_cast<PUCHAR>(data.data()+done),n,0)<0)
            throw std::runtime_error("Could not compute SHA-256.");
        done+=n;
    }
    std::array<unsigned char,32> digest{};
    if (BCryptFinishHash(h.value,digest.data(),static_cast<ULONG>(digest.size()),0)<0)
        throw std::runtime_error("Could not finish SHA-256.");
    constexpr char digits[]="0123456789abcdef";
    std::string out; out.reserve(64);
    for (auto v:digest) {out.push_back(digits[v>>4]);out.push_back(digits[v&15]);}
    return out;
}
void save_text_new(const std::wstring& path,const std::string& text) {
    // Never open or overwrite an existing file, even if the user picks a wrong name.
    File f{CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)};
    if (f.value==INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot create report. Choose a new file name or a writable folder.");
    std::size_t done=0;
    while (done<text.size()) {
        DWORD written=0;
        const DWORD want=static_cast<DWORD>(std::min<std::size_t>(text.size()-done,65536));
        if (!WriteFile(f.value,text.data()+done,want,&written,nullptr) || !written)
            throw std::runtime_error("The report could not be fully saved. Please choose another location.");
        done+=written;
    }
}
}
