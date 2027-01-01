#pragma once
#include "deep_core.h"
namespace metrodiag {
enum class ExportStatus {not_found, present, forwarded, unknown};
struct ExportProbe {std::string name;ExportStatus status=ExportStatus::unknown;};
std::vector<ExportProbe> probe_exports(Address base,std::uint32_t size,const Reader& reader,
                                      const std::vector<std::string>& names);
const char* export_status(ExportStatus status);
}
