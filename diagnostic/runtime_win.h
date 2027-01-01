#pragma once
#include "runtime_core.h"
namespace metrodiag {
// Finds exactly one running metro.exe and produces a local, sanitized report.
// Failure to identify or open the process throws a human-readable error.
std::string diagnose_running_game();
}
