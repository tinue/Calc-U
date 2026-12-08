// cuasm's debug info as Calc-U-1600 reads it (tests/fixtures/cuasm/,
// README.md there): every fixture through the listing formats, and the
// bytes of a listing against its binary.

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "debugger/CuasmListing.hpp"
#include "testing/Files.hpp"

namespace {

using calcu::debugger::Listing;

const std::string kFixtures = "tests/fixtures/cuasm/";

} // namespace

TEST(cuasm_listing_fixtures_read) {
    for (const char* name : {"memtest", "busrom", "page-b", "pc1600-rom-dumper"}) {
        Listing l;
        std::string error;
        const bool ok = calcu::debugger::loadListing(calcu::debugger::listingFormats(),
                                                     kFixtures + name + ".dbg.json", &l, &error);
        if (!ok) std::fprintf(stderr, "    %s: %s\n", name, error.c_str());
        CHECK(ok && l.format == "cuasm" && l.warnings.empty() && !l.lines.empty());
    }
}

TEST(cuasm_listing_bytes_are_the_binary_lh5801) {
    // The bytes come from the output beside the debug info: in order, they are the whole binary.
    Listing l;
    std::string error;
    CHECK(calcu::debugger::loadListing(calcu::debugger::listingFormats(), kFixtures + "memtest.dbg.json", &l, &error));
    std::vector<std::uint8_t> all;
    for (const auto& line : l.lines) all.insert(all.end(), line.bytes.begin(), line.bytes.end());
    CHECK(all == calcu::testing::readBytes(kFixtures + "memtest.bin"));
}
