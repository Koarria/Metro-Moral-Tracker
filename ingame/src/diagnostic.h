#pragma once
#include <cstdint>
// Diagnostic-only build; normal targets can compile the same sources without
// a logger. No raw address, score, chapter, path or executable byte is logged.
#ifdef METRO_CRASH_DIAGNOSTIC
#include <atomic>
namespace diagnostic {
void start(void* module) noexcept;
void event(const char* label) noexcept;
void result(const char* label,std::uint32_t code) noexcept;
void modules(void* module) noexcept;
}
#define DIAG(label) diagnostic::event(label)
#define DIAG_CODE(label,code) diagnostic::result(label,static_cast<std::uint32_t>(code))
#define DIAG_FIRST(label) do { static std::atomic<bool> done{false}; if(!done.load(std::memory_order_relaxed)&&!done.exchange(true,std::memory_order_relaxed)) DIAG(label); } while(false)
#define DIAG_FIRST_CODE(label,code) do { static std::atomic<bool> done{false}; if(!done.load(std::memory_order_relaxed)&&!done.exchange(true,std::memory_order_relaxed)) DIAG_CODE(label,code); } while(false)
#define DIAG_LIMIT(label,limit) do { static std::atomic<unsigned> count{0}; if(count.load(std::memory_order_relaxed)<(limit) && count.fetch_add(1,std::memory_order_relaxed)<(limit)) DIAG(label); } while(false)
#define DIAG_LIMIT_CODE(label,code,limit) do { static std::atomic<unsigned> count{0}; if(count.load(std::memory_order_relaxed)<(limit) && count.fetch_add(1,std::memory_order_relaxed)<(limit)) DIAG_CODE(label,code); } while(false)
#else
#define DIAG(label) ((void)0)
#define DIAG_CODE(label,code) ((void)0)
#define DIAG_FIRST(label) ((void)0)
#define DIAG_FIRST_CODE(label,code) ((void)0)
#define DIAG_LIMIT(label,limit) ((void)0)
#define DIAG_LIMIT_CODE(label,code,limit) ((void)0)
#endif
