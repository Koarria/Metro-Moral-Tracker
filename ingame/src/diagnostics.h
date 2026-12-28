#pragma once
#ifdef METRO_DIAGNOSTICS
#include <windows.h>
#include <cstdint>
namespace diag {
    enum Counter { Present, Present1, Drawn, Hidden, Skipped, Errors, Count };
    void start(HMODULE module,bool worker=true) noexcept;
    void event(const char* fmt,...) noexcept;
    void note(const char* tag,std::uint64_t key,const char* fmt,...) noexcept;
    std::uint64_t id(const void* ptr) noexcept;
    void count(Counter c) noexcept;
    void heartbeat() noexcept;
#ifdef METRO_RENDERER_TEST
    void finish_test() noexcept;
#endif
}
#define DIAG_EVENT(...) diag::event(__VA_ARGS__)
#define DIAG_NOTE(...) diag::note(__VA_ARGS__)
#define DIAG_COUNT(c) diag::count(diag::c)
#else
#define DIAG_EVENT(...) ((void)0)
#define DIAG_NOTE(...) ((void)0)
#define DIAG_COUNT(c) ((void)0)
#endif
