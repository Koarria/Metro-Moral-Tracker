#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mutex>
#include "MinHook.h"

namespace {
struct Slot { void** address; void* function; };
struct Hook { void* target; void* detour; bool queued; };
std::mutex lock;
Slot slots[32]{};
Hook hooks[32]{};
unsigned slotCount = 0, hookCount = 0;
}

// Remember where each method pointer lives. Only slots inside a loaded image.
void vtable_note_slot(void** slot) noexcept {
    std::lock_guard<std::mutex> g(lock);
    for (unsigned i = 0; i < slotCount; ++i) if (slots[i].address == slot) return;
    MEMORY_BASIC_INFORMATION region{};
    if (slotCount < 32 && VirtualQuery(slot, &region, sizeof(region)) &&
        region.State == MEM_COMMIT && region.Type == MEM_IMAGE)
        slots[slotCount++] = {slot, *slot};
}
MH_STATUS MH_Initialize() noexcept { return MH_OK; }
MH_STATUS MH_CreateHook(void* target, void* detour, void** original) noexcept {
    std::lock_guard<std::mutex> g(lock);
    if (hookCount >= 32) return MH_ERROR_NOT_CREATED;
    hooks[hookCount++] = {target, detour, false};
    *original = target; // the real function stays untouched
    return MH_OK;
}
MH_STATUS MH_QueueEnableHook(void* target) noexcept {
    std::lock_guard<std::mutex> g(lock);
    for (unsigned i = 0; i < hookCount; ++i)
        if (hooks[i].target == target) { hooks[i].queued = true; return MH_OK; }
    return MH_ERROR_NOT_CREATED;
}
MH_STATUS MH_ApplyQueued() noexcept {
    std::lock_guard<std::mutex> g(lock);
    for (unsigned h = 0; h < hookCount; ++h) {
        if (!hooks[h].queued) continue;
        bool patched = false;
        for (unsigned s = 0; s < slotCount; ++s) {
            if (slots[s].function != hooks[h].target) continue;
            DWORD old = 0;
            if (!VirtualProtect(slots[s].address, sizeof(void*), PAGE_READWRITE, &old))
                return MH_ERROR_MEMORY_PROTECT;
            const auto previous = InterlockedCompareExchangePointer(slots[s].address, hooks[h].detour, hooks[h].target);
            VirtualProtect(slots[s].address, sizeof(void*), old, &old);
            patched |= previous == hooks[h].target;
        }
        if (!patched) return MH_ERROR_NOT_CREATED;
    }
    return MH_OK;
}
