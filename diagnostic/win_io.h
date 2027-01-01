#pragma once
#include "core.h"
#include <string>
namespace metrodiag {
Bytes read_game_file(const std::wstring& path);
std::string sha256_bytes(const Bytes& data);
void save_text_new(const std::wstring& path, const std::string& text);
}
