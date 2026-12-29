#pragma once
#include <windows.h>
void diagnostic_init(HMODULE module) noexcept;
void diagnostic(const char* fmt, ...) noexcept;
