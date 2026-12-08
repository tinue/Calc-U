// cuasm's debug info as Calc-U-1403 reads it (tests/fixtures/cuasm/,
// README.md there): every fixture through the listing formats, the bytes of
// a listing against its binary, and the harness debugger's symbol readers.

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "debugger/CuasmListing.hpp"
#include "debugger/ListingSymbolReaders.hpp"
#include "testing/Files.hpp"

namespace {

using calcu::debugger::Listing;

const std::string kFixtures = "tests/fixtures/cuasm/";

} // namespace

TEST(cuasm_listing_fixtures_read) {
    for (const char* name : {"dapdemo", "data", "farcall", "opcodes", "rom0a", "count"}) {
        Listing l;
        std::string error;
        const bool ok = calcu::debugger::loadListing(calcu::debugger::listingFormats(),
                                                     kFixtures + name + ".dbg.json", &l, &error);
        if (!ok) std::fprintf(stderr, "    %s: %s\n", name, error.c_str());
        CHECK(ok && l.format == "cuasm" && l.warnings.empty() && !l.lines.empty());
    }
}

TEST(cuasm_listing_bytes_are_the_binary) {
    // The bytes come from the output beside the debug info: in order, they are the whole binary.
    Listing l;
    std::string error;
    CHECK(calcu::debugger::loadListing(calcu::debugger::listingFormats(), kFixtures + "data.dbg.json", &l, &error));
    std::vector<std::uint8_t> all;
    for (const auto& line : l.lines) all.insert(all.end(), line.bytes.begin(), line.bytes.end());
    CHECK(all == calcu::testing::readBytes(kFixtures + "data.bin"));
    CHECK(l.files.size() == 1 && l.files[0] == calcu::debugger::absolutePath(kFixtures + "data.asm"));
}

TEST(cuasm_symbol_readers_of_the_harness_debugger) {
    const auto readers = calcu::debugger::listingSymbolReaders();
    const std::string symbols = ".SYMBOLS:\nE030 START\n";
    const std::vector<std::uint8_t> table(symbols.begin(), symbols.end());
    CHECK(readers.front()->reads("t.sym", table) && !readers.back()->reads("t.sym", table));
    std::string error;
    const auto read = readers.front()->read(table, &error);
    CHECK(read && read->size() == 1);
    const std::vector<std::uint8_t> json = calcu::testing::readBytes(kFixtures + "dapdemo.dbg.json");
    CHECK(!readers.front()->reads("dapdemo.dbg.json", json) && readers.back()->reads("dapdemo.dbg.json", json));
    // Only the bytes come (the harness's `symbols`, a file or `bytes`): the
    // symbols need no output beside the debug info.
    error.clear();
    const auto labels = readers.back()->read(json, &error);
    if (!labels) std::fprintf(stderr, "    %s\n", error.c_str());
    CHECK(labels && labels->size() == 3 && labels->address("START") == 0xE030u && labels->address("DATA") == 0xE055u);
}
