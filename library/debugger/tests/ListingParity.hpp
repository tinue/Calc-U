// The products' parity tests of cuasm's debug info with an old assembler's
// listing (Calc-U-Asm's gate 4): the same lines and the same symbols.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "debugger/Listing.hpp"

namespace calcu::debugger::test {

// The line the debugger shows for each address of the listing, as text to
// compare and print: address, bytes, file name, line.
inline std::vector<std::string> lineTexts(const Listing& l) {
    std::vector<std::string> out;
    for (const ListingLine& line : l.lines) {
        char addr[8];
        std::snprintf(addr, sizeof addr, "%04X", line.addr);
        std::string bytes;
        for (std::uint8_t b : line.bytes) {
            char hex[4];
            std::snprintf(hex, sizeof hex, "%02X", b);
            bytes += hex;
        }
        out.push_back(std::string(addr) + " " + bytes + " " +
                      std::filesystem::path(l.files[std::size_t(line.file)]).filename().string() + ":" +
                      std::to_string(line.line));
    }
    return out;
}

// `old` (the listing of the assembler `format`) and `now` (cuasm's) give
// the same lines and symbols, but for the known names only the old one
// has (`oldOnly`) or only cuasm's has (`cuasmOnly`); each difference is
// printed for the case `name`.
inline bool sameLinesAndSymbols(const Listing& old, const Listing& now, const std::string& name,
                                const std::string& format, const std::set<std::string>& oldOnly = {},
                                const std::set<std::string>& cuasmOnly = {}) {
    bool ok = true;
    const std::vector<std::string> a = lineTexts(old), b = lineTexts(now);
    for (std::size_t i = 0; i < std::max(a.size(), b.size()); ++i) {
        const std::string x = i < a.size() ? a[i] : "-", y = i < b.size() ? b[i] : "-";
        if (x != y) {
            std::fprintf(stderr, "    %s line %zu: %s %s, cuasm %s\n", name.c_str(), i, format.c_str(), x.c_str(),
                         y.c_str());
            ok = false;
        }
    }
    for (const auto& [symbol, value] : old.symbols) {
        if (oldOnly.count(symbol)) {
            if (now.symbols.count(symbol)) {
                std::fprintf(stderr, "    %s: symbol %s is known as %s's only, but cuasm's has it\n", name.c_str(),
                             symbol.c_str(), format.c_str());
                ok = false;
            }
            continue;
        }
        const auto it = now.symbols.find(symbol);
        if (it == now.symbols.end() || it->second != value) {
            std::fprintf(stderr, "    %s: symbol %s %04X in %s's, %s in cuasm's\n", name.c_str(), symbol.c_str(),
                         value, format.c_str(), it == now.symbols.end() ? "missing" : "another value");
            ok = false;
        }
    }
    for (const auto& [symbol, value] : now.symbols)
        if (!old.symbols.count(symbol) && !cuasmOnly.count(symbol)) {
            std::fprintf(stderr, "    %s: symbol %s %04X only in cuasm's\n", name.c_str(), symbol.c_str(), value);
            ok = false;
        }
    return ok;
}

} // namespace calcu::debugger::test
