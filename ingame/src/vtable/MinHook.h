// Minimal replacement for the MinHook calls used by hooks_dxgi.cpp.
// Only COM vtable pointers are exchanged: no thread suspension, no trampolines,
// no machine code is modified.
#pragma once
enum MH_STATUS { MH_OK = 0, MH_ERROR_ALREADY_INITIALIZED, MH_ERROR_NOT_CREATED, MH_ERROR_MEMORY_PROTECT };
void vtable_note_slot(void** slot) noexcept;
MH_STATUS MH_Initialize() noexcept;
MH_STATUS MH_CreateHook(void* target, void* detour, void** original) noexcept;
MH_STATUS MH_QueueEnableHook(void* target) noexcept;
MH_STATUS MH_ApplyQueued() noexcept;
