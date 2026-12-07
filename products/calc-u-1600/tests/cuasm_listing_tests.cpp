// Debugger parity of cuasm with the old assemblers (Calc-U-Asm's gate 4):
//
// - M2, sdas: the SDK's two PC-1500 templates, memtest and the DAP fixture
//   rom.asm, against sdaslh5801's .rst;
// - M3, zasm: the SDK's two PC-1600 templates, the host-drive ROM and the zasm
//   listing fixtures (include_main, page-b, pc1600-rom-dumper), against
//   zasm's .lst.
//
// Each converted and assembled by cuasm (tests/fixtures/cuasm/, written by
// Calc-U-Asm's oracle/m2_gate4.py and oracle/m3_gate4.py), read through the
// product's listing formats, gives the same lines (address, bytes, file
// name, line) and the same symbols as the old assembler's listing.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <regex>
#include <set>
#include <string>
#include <vector>

#include "../core/Debug/Listing/ListingFormats.hpp"
#include "TestHarness.hpp"
#include "debugger/Listing.hpp"
#include "testing/Files.hpp"

namespace {

using calcu::debugger::Listing;

const std::string kFixtures = "tests/fixtures/";

std::string fileName(const std::string& path) {
    return std::filesystem::path(path).filename().string();
}

// The line the debugger shows for each address of the listing, as text to compare and print.
std::vector<std::string> lineMap(const Listing& l) {
    std::vector<std::string> out;
    for (const auto& line : l.lines) {
        char addr[8];
        std::snprintf(addr, sizeof addr, "%04X", line.addr);
        std::string bytes;
        for (std::uint8_t b : line.bytes) {
            char hex[4];
            std::snprintf(hex, sizeof hex, "%02X", b);
            bytes += hex;
        }
        out.push_back(std::string(addr) + " " + bytes + " " + fileName(l.files[std::size_t(line.file)]) + ":" +
                      std::to_string(line.line));
    }
    return out;
}

// The known differences of a case: names only the old listing has, names only cuasm's has.
struct Known {
    std::set<std::string> oldOnly, cuasmOnly;
};

// Where the conversion moved lines (zasm's `a \ b` gives two cuasm lines), cuasm/NAME.lines gives, for each line
// of the converted source, the old source's line: cuasm's lines of the main source are taken back to those, and
// the lines that come from one old line become one (their bytes in a row).
void mapLines(Listing& l, const std::string& name) {
    const std::string path = kFixtures + "cuasm/" + name + ".lines";
    if (!std::filesystem::exists(path)) return;
    std::vector<int> old;
    const std::string text = calcu::testing::readText(path);
    for (std::size_t at = 0, end; at < text.size(); at = end + 1) {
        end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        if (end > at) old.push_back(std::stoi(text.substr(at, end - at)));
    }
    std::vector<calcu::debugger::ListingLine> merged;
    for (auto line : l.lines) {
        if (line.file == 0) line.line = line.line > 0 && std::size_t(line.line) <= old.size() ? old[line.line - 1] : -1;
        if (!merged.empty() && merged.back().file == line.file && merged.back().line == line.line &&
            merged.back().addr + merged.back().bytes.size() == line.addr)
            merged.back().bytes.insert(merged.back().bytes.end(), line.bytes.begin(), line.bytes.end());
        else
            merged.push_back(std::move(line));
    }
    l.lines = std::move(merged);
}

bool same(const std::string& oldListing, const std::string& format, const std::string& name,
          const Known& known = {}) {
    Listing old, now;
    std::string error;
    if (!calcu::debugger::loadListing(debug::listingFormats(), kFixtures + oldListing, &old, &error) ||
        !calcu::debugger::loadListing(debug::listingFormats(), kFixtures + "cuasm/" + name + ".dbg.json", &now,
                                      &error)) {
        std::fprintf(stderr, "    %s: %s\n", name.c_str(), error.c_str());
        return false;
    }
    mapLines(now, name);
    bool ok = old.format == format && now.format == "cuasm" && old.warnings.empty() && now.warnings.empty();
    for (const auto& w : old.warnings)
        std::fprintf(stderr, "    %s: %s: %s\n", name.c_str(), format.c_str(), w.c_str());
    for (const auto& w : now.warnings) std::fprintf(stderr, "    %s: cuasm: %s\n", name.c_str(), w.c_str());
    const std::vector<std::string> a = lineMap(old), b = lineMap(now);
    for (std::size_t i = 0; i < std::max(a.size(), b.size()); ++i) {
        const std::string x = i < a.size() ? a[i] : "-", y = i < b.size() ? b[i] : "-";
        if (x != y) {
            std::fprintf(stderr, "    %s line %zu: %s %s, cuasm %s\n", name.c_str(), i, format.c_str(), x.c_str(),
                         y.c_str());
            ok = false;
        }
    }
    for (const auto& [symbol, value] : old.symbols) {
        if (known.oldOnly.count(symbol)) {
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
        if (!old.symbols.count(symbol) && !known.cuasmOnly.count(symbol)) {
            std::fprintf(stderr, "    %s: symbol %s %04X only in cuasm's\n", name.c_str(), symbol.c_str(), value);
            ok = false;
        }
    return ok;
}

// zasm's names of a code segment (`#code CODE, …` defines CODE, CODE_end and CODE_size; an `org` without one
// `_end` and `_size`), from the listing's segment table: cuasm has none of them.
std::set<std::string> zasmSegments(const std::string& lst) {
    static const std::regex kSegment(R"((?:^|\n)#CODE +(\w*) *= \$)");
    std::set<std::string> out;
    const std::string text = calcu::testing::readText(kFixtures + lst);
    for (auto it = std::sregex_iterator(text.begin(), text.end(), kSegment); it != std::sregex_iterator(); ++it) {
        const std::string n = (*it)[1].str();
        if (!n.empty()) out.insert(n);
        out.insert(n + "_end");
        out.insert(n + "_size");
    }
    return out;
}

// The far-call macros of a zasm include (`B3RDSK macro` / rst 20H / defb 3 / defw 4008H / endm): in cuasm they are
// banked constants (B3RDSK = 0x4008 @ 3), symbols zasm's listing does not have.
std::set<std::string> zasmMacros(const std::string& inc) {
    static const std::regex kMacro(R"((?:^|\n)(\w+)[ \t]+macro\b)");
    std::set<std::string> out;
    const std::string text = calcu::testing::readText(kFixtures + inc);
    for (auto it = std::sregex_iterator(text.begin(), text.end(), kMacro); it != std::sregex_iterator(); ++it)
        out.insert((*it)[1].str());
    return out;
}

bool sameAsZasm(const std::string& name, const std::set<std::string>& cuasmOnly = {}) {
    const std::string lst = "listings/zasm/" + name + ".lst";
    return same(lst, "zasm", name, {zasmSegments(lst), cuasmOnly});
}

} // namespace

TEST(cuasm_listing_parity_with_sdas) {
    CHECK(same("listings/sdas-lh5801/pc1500a-program.rst", "sdas", "pc1500a-program"));
    CHECK(same("listings/sdas-lh5801/pc1500-bus-rom.rst", "sdas", "pc1500-bus-rom"));
    CHECK(same("listings/sdas-lh5801/memtest.rst", "sdas", "memtest"));
    CHECK(same("dap/pc1500-bus-rom/rom.rst", "sdas", "rom"));
}

TEST(cuasm_listing_parity_with_zasm) {
    const std::set<std::string> farCalls = zasmMacros("listings/zasm/PC1600.inc");
    CHECK(farCalls.size() > 100 && farCalls.count("B3RDSK"));
    CHECK(sameAsZasm("pc1600-program", farCalls));
    CHECK(sameAsZasm("pc1600-bus-rom"));
    CHECK(sameAsZasm("hostdrive"));
    CHECK(sameAsZasm("include_main"));
    CHECK(sameAsZasm("page-b"));
    CHECK(sameAsZasm("pc1600-rom-dumper"));
}

TEST(cuasm_listing_bytes_are_the_binary_lh5801) {
    // The bytes come from the output beside the debug info: in order, they are the whole binary.
    Listing l;
    std::string error;
    CHECK(calcu::debugger::loadListing(debug::listingFormats(), kFixtures + "cuasm/memtest.dbg.json", &l, &error));
    std::vector<std::uint8_t> all;
    for (const auto& line : l.lines) all.insert(all.end(), line.bytes.begin(), line.bytes.end());
    CHECK(all == calcu::testing::readBytes(kFixtures + "cuasm/memtest.bin"));
}
