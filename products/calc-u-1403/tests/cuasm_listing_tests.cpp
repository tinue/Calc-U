// Debugger parity of cuasm with sc61 (Calc-U-Asm's M1 gate 4): each sc61
// fixture and the c1403 template, converted and assembled by cuasm
// (tests/fixtures/cuasm/, written by Calc-U-Asm's oracle/m1_gate4.py),
// read through the product's listing formats, gives the same lines
// (address, bytes, file name, line) and the same symbols as sc61's
// listing (tests/fixtures/sc61/).

#include <cstdint>
#include <string>
#include <vector>

#include "Sc61Listing.hpp"
#include "TestHarness.hpp"
#include "debugger/Listing.hpp"
#include "debugger/tests/ListingParity.hpp"
#include "testing/Files.hpp"

namespace {

using calcu::debugger::Listing;

const std::string kFixtures = "tests/fixtures/";

bool same(const std::string& name) {
    Listing old, now;
    std::string error;
    if (!calcu::debugger::loadListing(c1403::listingFormats1403(), kFixtures + "sc61/" + name + ".lst", &old, &error) ||
        !calcu::debugger::loadListing(c1403::listingFormats1403(), kFixtures + "cuasm/" + name + ".dbg.json", &now,
                                      &error)) {
        std::fprintf(stderr, "    %s: %s\n", name.c_str(), error.c_str());
        return false;
    }
    const bool ok = old.format == "sc61" && now.format == "cuasm" && now.warnings.empty();
    return calcu::debugger::test::sameLinesAndSymbols(old, now, name, "sc61") && ok;
}

} // namespace

TEST(cuasm_listing_parity_with_sc61) {
    for (const char* name : {"dapdemo", "data", "farcall", "opcodes", "rom0a", "count"}) CHECK(same(name));
}

TEST(cuasm_listing_bytes_are_the_binary) {
    // The bytes come from the output beside the debug info: in order, they are the whole binary.
    Listing l;
    std::string error;
    CHECK(calcu::debugger::loadListing(c1403::listingFormats1403(), kFixtures + "cuasm/data.dbg.json", &l, &error));
    std::vector<std::uint8_t> all;
    for (const auto& line : l.lines) all.insert(all.end(), line.bytes.begin(), line.bytes.end());
    CHECK(all == calcu::testing::readBytes(kFixtures + "cuasm/data.bin"));
    CHECK(l.files.size() == 1 && l.files[0] == calcu::debugger::absolutePath(kFixtures + "cuasm/data.asm"));
}
