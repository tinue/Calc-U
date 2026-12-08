// Headless tests for the listings (debugger/Listing, cuasm's debug info)
// and the source map (debugger/SourceMap) on Calc-U-1600's fixtures:
//
//   cuasm/memtest.*             examples/machine-code/memtest.asm (ENTRY 0x40C5),
//                               assembled by cuasm (fixtures/cuasm/README.md)
//   listings/symbols.sym        a .SYMBOLS: table
//
// Build & run: see tools/run_tests.sh (from the repo root)

#include <cstdint>
#include <string>
#include <vector>

#include "debugger/CuasmListing.hpp"
#include "debugger/SourceMap.hpp"
#include "TestHarness.hpp"
#include "testing/Files.hpp"

namespace {

const std::string kDir = "tests/fixtures/";

bool load(const std::string& name, calcu::debugger::Listing* out, std::string* error) {
    return calcu::debugger::loadListing(calcu::debugger::listingFormats(), kDir + name, out, error);
}

TEST(listing_symbols_file) {
    calcu::debugger::Listing l;
    std::string error;
    CHECK(calcu::debugger::loadSymbolFile(kDir + "listings/symbols.sym", &l, &error));
    CHECK(l.symbols.size() == 3);
    CHECK(l.symbols.at("BANKSEL_1500") == 0x5808 && l.symbols.at("FIRMWARE_START") == 0x00C5);
    CHECK(!calcu::debugger::loadSymbolFile(kDir + "cuasm/memtest.asm", &l, &error));
}

// ── SourceMap ─────────────────────────────────────────────────────────────

TEST(listing_source_map) {
    calcu::debugger::Listing memtest;
    std::string error;
    CHECK(load("cuasm/memtest.dbg.json", &memtest, &error));
    const std::string asmFile = memtest.files[0];
    std::vector<uint8_t> mem(65536, 0);
    std::vector<uint8_t> image = calcu::testing::readBytes(kDir + "cuasm/memtest.bin");
    for (size_t i = 0; i < image.size(); i++) mem[0x40C5 + i] = image[i];
    const calcu::debugger::CodePeek peek = [&mem](int, uint16_t a, uint8_t* v) { *v = mem[a]; return true; };
    int pvNow = 0;
    // The one qualifier field here: pv.
    const calcu::debugger::BankMatch match = [&pvNow](int, const calcu::debugger::Qualifier& k, uint16_t) {
        for (const auto& f : k.fields)
            if (f.name == "pv" && f.value != std::to_string(pvNow)) return false;
        return true;
    };

    calcu::debugger::SourceMap map;
    const uint16_t hi = uint16_t(0x40C5 + image.size() - 1);
    const int id = map.addLoaded(1, memtest, {}, 0x40C5, hi, "memtest.dbg.json");
    CHECK(map.verify(id, match, peek) == 0 && !map.binding(id)->stale);

    calcu::debugger::SourceLocation loc;
    CHECK(map.lookup(1, 0x40CE, match, &loc) && loc.file == asmFile && loc.line == 90);
    CHECK(map.lookup(1, 0x40CF, match, &loc) && loc.line == 90); // inside the instruction
    CHECK(!map.lookup(2, 0x40CE, match, &loc));                  // other CPU
    CHECK(!map.lookup(1, 0x5000, match, &loc));

    int resolved = 0;
    auto addrs = map.addressesFor(asmFile, 86, &resolved);       // "MEMTEST:" -- no code on the label line
    CHECK(resolved == 89 && addrs.size() == 1 && addrs[0].addr == 0x40CC && addrs[0].thread == 1);
    addrs = map.addressesFor(asmFile, 1, &resolved);             // the header comment
    CHECK(resolved == 74 && addrs.size() == 1 && addrs[0].addr == 0x40C5);
    CHECK(map.addressesFor(asmFile, 9999, &resolved).empty() && resolved == 0);
    CHECK(map.knowsFile(asmFile) && !map.knowsFile("/nowhere.asm"));

    uint16_t v = 0;
    CHECK(map.symbolValue("ERR_FLAG", &v) && v == 0x40C7);
    CHECK(map.symbolAt(1, 0x40CC) == "MEMTEST");

    // Overwritten code: a live lookup with peek falls back; verify marks it stale.
    mem[0x40CE] = 0x00;
    CHECK(!map.lookup(1, 0x40CE, match, &loc, peek));
    CHECK(map.lookup(1, 0x40CC, match, &loc, peek));             // other lines still match
    CHECK(map.verify(id, match, peek) == 1 && map.binding(id)->stale);
    CHECK(!map.lookup(1, 0x40CC, match, &loc));
    CHECK(!map.symbolValue("ERR_FLAG", &v));                     // a stale listing's symbols don't count
    CHECK(map.addressesFor(asmFile, 89, &resolved).empty());
    mem[0x40CE] = 0xAE;
    CHECK(map.verify(id, match, peek) == 0);
    CHECK(map.symbolValue("ERR_FLAG", &v) && v == 0x40C7);

    // A static listing with a PV qualifier, underneath the loaded one.
    const int rom = map.addStatic(1, memtest, calcu::debugger::Qualifier{{{"pv", "1", "pv=1"}}}, "rom-at-pv1");
    CHECK(map.lookup(1, 0x40CE, match, &loc) && loc.binding == id); // loaded wins
    map.remove(id);
    CHECK(!map.lookup(1, 0x40CE, match, &loc));                      // pv is 0
    pvNow = 1;
    CHECK(map.lookup(1, 0x40CE, match, &loc) && loc.binding == rom);
    addrs = map.addressesFor(asmFile, 90, &resolved);
    CHECK(addrs.size() == 1 && addrs[0].key.describe() == "pv=1");

    // A newer load replaces only the loads it overlaps.
    calcu::debugger::SourceMap loads;
    const int a = loads.addLoaded(1, memtest, {}, 0x40C5, 0x40FF, "a");
    const int b = loads.addLoaded(1, memtest, {}, 0x4100, hi, "b");
    CHECK(loads.bindings().size() == 2);
    const int c = loads.addLoaded(1, memtest, {}, 0x40F0, 0x4110, "c");
    CHECK(loads.bindings().size() == 1 && !loads.binding(a) && !loads.binding(b) && loads.binding(c));
    loads.addLoaded(2, memtest, {}, 0x40C5, hi, "other cpu");
    CHECK(loads.bindings().size() == 2);
}

TEST(symbols_per_binding) {
    // Symbols carry the thread and bank key of the binding that defines
    // them; a stale binding's symbols don't count.
    auto reader = [](const std::string& path, std::vector<std::string>* lines) {
        if (path.find("lh.sym") != std::string::npos) *lines = {".SYMBOLS:", "C003 LOOP", "C010 ONLY_LH"};
        else if (path.find("z.sym") != std::string::npos) *lines = {".SYMBOLS:", "0100 LOOP"};
        else return false;
        return true;
    };
    calcu::debugger::Listing lh, z;
    std::vector<std::string> warnings;
    CHECK(calcu::debugger::loadListingWithSymbols(calcu::debugger::listingFormats(), {}, {}, {"/x/lh.sym"}, &lh, &warnings, reader) && warnings.empty());
    CHECK(calcu::debugger::loadListingWithSymbols(calcu::debugger::listingFormats(), {}, {}, {"/x/z.sym", "/x/missing.sym"}, &z, &warnings, reader));
    CHECK(warnings.size() == 1 && lh.symbols.size() == 2 && z.symbols.size() == 1);
    calcu::debugger::Listing none;
    CHECK(!calcu::debugger::loadListingWithSymbols(calcu::debugger::listingFormats(), {}, {}, {"/x/missing.sym"}, &none, &warnings, reader));

    calcu::debugger::SourceMap map;
    map.addStatic(2, lh, calcu::debugger::Qualifier{{{"pv", "1", "pv=1"}}}, "lh.sym");
    const int zid = map.addLoaded(1, z, {}, 0x0100, 0x01FF, "z.sym");
    calcu::debugger::SourceMap::SymbolInfo info;
    CHECK(map.findSymbol("LOOP", &info) && info.thread == 1 && info.value == 0x0100 && info.binding == zid); // loaded first
    CHECK(map.findSymbol("ONLY_LH", &info) && info.thread == 2 && info.value == 0xC010 && info.key.describe() == "pv=1");
    // A symbols-only binding has no lines, so it is never stale.
    CHECK(map.verify(zid, {}, [](int, uint16_t, uint8_t*) { return false; }) == 0 && !map.binding(zid)->stale);
    CHECK(!map.findSymbol("NOPE", &info));
}

} // namespace
