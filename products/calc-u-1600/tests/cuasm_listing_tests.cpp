// Debugger parity of cuasm with sdas (Calc-U-Asm's M2 gate 4): the SDK's
// two PC-1500 templates, memtest and the DAP fixture rom.asm, converted and
// assembled by cuasm (tests/fixtures/cuasm/, written by Calc-U-Asm's
// oracle/m2_gate4.py), read through the product's listing formats, give the
// same lines (address, bytes, file name, line) and the same symbols as
// sdaslh5801's .rst.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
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

bool same(const std::string& sdasRst, const std::string& name) {
    Listing old, now;
    std::string error;
    if (!calcu::debugger::loadListing(debug::listingFormats(), kFixtures + sdasRst, &old, &error) ||
        !calcu::debugger::loadListing(debug::listingFormats(), kFixtures + "cuasm/" + name + ".dbg.json", &now,
                                      &error)) {
        std::fprintf(stderr, "    %s: %s\n", name.c_str(), error.c_str());
        return false;
    }
    bool ok = old.format == "sdas" && now.format == "cuasm" && old.warnings.empty() && now.warnings.empty();
    const std::vector<std::string> a = lineMap(old), b = lineMap(now);
    for (std::size_t i = 0; i < std::max(a.size(), b.size()); ++i) {
        const std::string x = i < a.size() ? a[i] : "-", y = i < b.size() ? b[i] : "-";
        if (x != y) {
            std::fprintf(stderr, "    %s line %zu: sdas %s, cuasm %s\n", name.c_str(), i, x.c_str(), y.c_str());
            ok = false;
        }
    }
    for (const auto& [symbol, value] : old.symbols) {
        const auto it = now.symbols.find(symbol);
        if (it == now.symbols.end() || it->second != value) {
            std::fprintf(stderr, "    %s: symbol %s %04X in sdas's, %s in cuasm's\n", name.c_str(), symbol.c_str(),
                         value, it == now.symbols.end() ? "missing" : "another value");
            ok = false;
        }
    }
    for (const auto& [symbol, value] : now.symbols)
        if (!old.symbols.count(symbol)) {
            std::fprintf(stderr, "    %s: symbol %s %04X only in cuasm's\n", name.c_str(), symbol.c_str(), value);
            ok = false;
        }
    return ok;
}

} // namespace

TEST(cuasm_listing_parity_with_sdas) {
    CHECK(same("listings/sdas-lh5801/pc1500a-program.rst", "pc1500a-program"));
    CHECK(same("listings/sdas-lh5801/pc1500-bus-rom.rst", "pc1500-bus-rom"));
    CHECK(same("listings/sdas-lh5801/memtest.rst", "memtest"));
    CHECK(same("dap/pc1500-bus-rom/rom.rst", "rom"));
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
