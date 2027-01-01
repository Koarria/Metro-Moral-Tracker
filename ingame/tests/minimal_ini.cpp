#include "hotkeys.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

using namespace hotkeys;

static bool matches(const ParseResult& r, int hints, int hud, HudPosition pos) {
    return r.foundSection && r.foundPosition && !r.invalidHints && !r.invalidHud &&
           !r.conflict && !r.invalidPosition && r.keys.hints == hints &&
           r.keys.hud == hud && r.position == pos;
}

static bool replace_once(std::string& data, const std::string& before, const std::string& after) {
    const auto at = data.find(before);
    if (at == std::string::npos) return false;
    data.replace(at, before.size(), after);
    return true;
}

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream input(argv[1], std::ios::binary);
    if (!input) return 2;
    std::string bytes((std::istreambuf_iterator<char>(input)), {});
    // The production loader only parses files shorter than its 16385-byte buffer.
    if (bytes.size() >= 16385 || bytes.find("; THIRD-PARTY NOTICES") == std::string::npos)
        return 3;
    if (!matches(parse_ini(bytes), 0x78, 0x79, HudPosition::topLeft)) return 4;
    if (!replace_once(bytes, "ToggleHints=F9", "ToggleHints=F8") ||
        !replace_once(bytes, "ToggleHUD=F10", "ToggleHUD=F11") ||
        !replace_once(bytes, "Position=TopLeft", "Position=TopRight")) return 5;
    if (bytes.size() >= 16385 ||
        !matches(parse_ini(bytes), 0x77, 0x7A, HudPosition::topRight)) return 6;
    std::cout << "Packaged INI: all notices ignored by real parser; default and customized settings passed.\n";
    return 0;
}
