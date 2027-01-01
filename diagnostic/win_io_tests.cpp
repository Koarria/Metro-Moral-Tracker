#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "win_io.h"
#include <iostream>
#include <stdexcept>
using namespace metrodiag;
static void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int main(){
    wchar_t tmp[MAX_PATH]{},base[MAX_PATH]{};
    if(!GetTempPathW(MAX_PATH,tmp)||!GetTempFileNameW(tmp,L"mld",0,base))return 1;
    const std::wstring path=std::wstring(base)+L".txt";
    int ret=1;
    try {
        const Bytes abc{'a','b','c'};
        check(sha256_bytes(abc)=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","SHA-256 test vector");
        save_text_new(path,"abc");
        check(read_game_file(path)==abc,"read file exact bytes");
        bool refused=false;
        try{save_text_new(path,"replacement");}catch(const std::exception&){refused=true;}
        check(refused&&read_game_file(path)==abc,"existing file not overwritten");
        std::cout<<"Windows SHA-256, read-only input and exclusive output passed.\n";ret=0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";}
    DeleteFileW(path.c_str());DeleteFileW(base);return ret;
}
