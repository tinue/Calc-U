// Headless tests for the listing parsers (core/Debug/Listing/) and the
// source map (core/Debug/SourceMap). Same assert-and-tally style as
// lh5801_tests.cpp. The fixtures under tests/fixtures/listings/ are
// real assembler output:
//
//   sdas-lh5801/memtest.*       examples/machine-code/memtest.asm (ENTRY 0x40C5) through
//                               sdaslh5801 -plosgff + sdld (the .rst), plus
//                               its linked image memtest_stock.bin
//   sdas-lh5801/include_main.*  an .include, and a .db that wraps
//   sdas-lh5801/pc1500*.*       Calc-U-SDK's PC-1500 templates (+ PC1500.inc), the sdas side of
//                               cuasm_listing_tests.cpp (fixtures/cuasm/README.md)
//   sdas-z80/blink.*            sdasz80 -plosgff + sdldz80 -b CODE=0xC0C5:
//                               the .lst holds area offsets, the .rst the
//                               linked addresses
//   zasm/pc1600-rom-dumper.*    zasm -uwy of the PC-1600 ROM dumper (+ its .bin)
//   zasm/include_main.*         #include, and data lines that wrap
//   zasm/page-b.*               two instructions at 4000H, page B (the DAP
//                               tests' bank qualifier there)
//   zasm/pc1600-*.*, hostdrive.* Calc-U-SDK's PC-1600 templates (+ PC1600.inc) and
//                               firmware/pc1600-hostdrive, frozen: the zasm side of
//                               cuasm_listing_tests.cpp (fixtures/cuasm/README.md)
//   symbols.sym                 a .SYMBOLS: table
//
// Build & run: see tools/run_tests.sh (from the repo root)

#include <cstdint>
#include <cstdio>
#include <regex>
#include <string>
#include <vector>

#include "../core/Debug/Listing/ListingFormats.hpp"
#include "debugger/SourceMap.hpp"
#include "TestHarness.hpp"
#include "testing/Files.hpp"
#include "debugger/tests/ListingLookup.hpp"

namespace {

using calcu::debugger::test::lineAt;

const std::string kDir = "tests/fixtures/listings/";

bool load(const std::string& name, calcu::debugger::Listing* out, std::string* error) {
    return calcu::debugger::loadListing(debug::listingFormats(), kDir + name, out, error);
}

bool endsWith(const std::string& s, const std::string& tail) {
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

std::string fileOf(const calcu::debugger::Listing& l, const calcu::debugger::ListingLine* line) {
    return line ? l.files[size_t(line->file)] : std::string();
}

size_t totalBytes(const calcu::debugger::Listing& l) {
    size_t n = 0;
    for (const auto& line : l.lines) n += line.bytes.size();
    return n;
}

TEST(sdas_lh5801_memtest) {
    calcu::debugger::Listing l;
    std::string error;
    CHECK(load("sdas-lh5801/memtest.rst", &l, &error));
    CHECK(l.format == "sdas");
    CHECK(!l.files.empty() && endsWith(l.files[0], "sdas-lh5801/memtest.asm"));
    CHECK(l.warnings.empty());
    const calcu::debugger::ListingLine* first = lineAt(l, 0x40C5);
    CHECK(first && first->line == 74 && first->bytes == std::vector<uint8_t>({0x8E, 0x05}));
    const calcu::debugger::ListingLine* sta = lineAt(l, 0x40CE);
    CHECK(sta && sta->line == 90 && sta->bytes.size() == 3);
    // Full-length names from the source column (the .sym table cuts them to 8).
    CHECK(l.symbols.count("ERR_ACTUAL") && l.symbols.at("ERR_ACTUAL") == 0x40CB);
    CHECK(l.symbols.count("MEMTEST") && l.symbols.at("MEMTEST") == 0x40CC);
    CHECK(l.symbols.count("ENTRY") && l.symbols.at("ENTRY") == 0x40C5);   // .equ
    CHECK(l.symbols.count("BOTTOM_H") && l.symbols.at("BOTTOM_H") == 0x7867);

    // Every byte agrees with the shipped binary built from the same source.
    std::vector<uint8_t> image = calcu::testing::readBytes("tests/fixtures/listings/sdas-lh5801/memtest_stock.bin");
    CHECK(totalBytes(l) == image.size());
    bool same = !image.empty();
    for (const auto& line : l.lines)
        for (size_t k = 0; k < line.bytes.size(); k++) {
            const size_t off = size_t(line.addr - 0x40C5) + k;
            same = same && off < image.size() && image[off] == line.bytes[k];
        }
    CHECK(same);
}

// sdaslh5801 prints addresses and equates of 8000H and up with eight digits
// (FFFF8000) and shifts the rest of the line: a ROM extension's listing.
TEST(sdas_lh5801_high_addresses) {
    calcu::debugger::Listing l;
    std::string error;
    CHECK(load("sdas-lh5801/busrom.rst", &l, &error));
    CHECK(l.warnings.empty());
    const calcu::debugger::ListingLine* first = lineAt(l, 0x8000);
    CHECK(first && first->line == 15 && first->bytes == std::vector<uint8_t>({0x38}));
    const calcu::debugger::ListingLine* lda = lineAt(l, 0x8002);
    CHECK(lda && lda->line == 17 && lda->bytes == std::vector<uint8_t>({0xA5, 0x90, 0x00}));
    const calcu::debugger::ListingLine* table = lineAt(l, 0x8006);
    CHECK(table && table->bytes.size() == 8); // the wrapped data line
    CHECK(l.symbols.count("BUSHIT") && l.symbols.at("BUSHIT") == 0x8002);
    CHECK(l.symbols.count("SCRATCH") && l.symbols.at("SCRATCH") == 0x9000);   // .equ

    std::vector<uint8_t> image = calcu::testing::readBytes("tests/fixtures/listings/sdas-lh5801/busrom.bin");
    CHECK(totalBytes(l) == image.size());
    bool same = !image.empty();
    for (const auto& line : l.lines)
        for (size_t k = 0; k < line.bytes.size(); k++) {
            const size_t off = size_t(line.addr - 0x8000) + k;
            same = same && off < image.size() && image[off] == line.bytes[k];
        }
    CHECK(same);
}

TEST(sdas_include_and_wrapped_data) {
    calcu::debugger::Listing l;
    std::string error;
    CHECK(load("sdas-lh5801/include_main.lst", &l, &error));
    CHECK(l.files.size() == 2 && endsWith(l.files[1], "include_part.asm"));
    const calcu::debugger::ListingLine* sjp = lineAt(l, 0x40C5);
    CHECK(sjp && sjp->line == 4 && sjp->bytes == std::vector<uint8_t>({0xBE, 0x40, 0xC8})); // r markers dropped
    const calcu::debugger::ListingLine* nop = lineAt(l, 0x40C8);
    CHECK(nop && endsWith(fileOf(l, nop), "include_part.asm") && nop->line == 3);
    const calcu::debugger::ListingLine* data = lineAt(l, 0x40CA);
    CHECK(data && endsWith(fileOf(l, data), "include_main.asm") && data->line == 7 && data->bytes.size() == 15);
    const calcu::debugger::ListingLine* bch = lineAt(l, 0x40D9);
    CHECK(bch && bch->line == 8 && endsWith(fileOf(l, bch), "include_main.asm"));
    CHECK(l.symbols.count("HELPER") && l.symbols.at("HELPER") == 0x40C8);
}

TEST(sdas_z80_relocated) {
    calcu::debugger::Listing rst, lst;
    std::string error;
    CHECK(load("sdas-z80/blink.rst", &rst, &error));
    CHECK(endsWith(rst.files[0], "sdas-z80/blink.asm"));
    const calcu::debugger::ListingLine* ld = lineAt(rst, 0xC0C5);
    CHECK(ld && ld->line == 8 && ld->bytes == std::vector<uint8_t>({0x21, 0xD8, 0xC0}));
    const calcu::debugger::ListingLine* call = lineAt(rst, 0xC0CB);
    CHECK(call && call->line == 12 && call->bytes == std::vector<uint8_t>({0xCD, 0xD1, 0xC0}));
    const calcu::debugger::ListingLine* djnz = lineAt(rst, 0xC0D4);
    CHECK(djnz && djnz->line == 19);
    CHECK(rst.symbols.count("start") && rst.symbols.at("start") == 0xC0C5);
    CHECK(rst.symbols.count("counter") && rst.symbols.at("counter") == 0xC0D8);
    CHECK(!rst.symbols.count("1$"));
    CHECK(totalBytes(rst) == 0xC0D9 - 0xC0C5);
    // The unlinked .lst holds area offsets.
    CHECK(load("sdas-z80/blink.lst", &lst, &error));
    CHECK(lineAt(lst, 0x0000) && lineAt(lst, 0x0000)->line == 8);
}

TEST(zasm_include_and_wrapped_data) {
    calcu::debugger::Listing l;
    std::string error;
    CHECK(load("zasm/include_main.lst", &l, &error));
    CHECK(l.format == "zasm");
    CHECK(l.files.size() == 2 && endsWith(l.files[0], "zasm/include_main.asm"));
    const calcu::debugger::ListingLine* call = lineAt(l, 0xC0C5);
    CHECK(call && call->line == 3 && call->bytes.size() == 3);
    const calcu::debugger::ListingLine* nop = lineAt(l, 0xC0C8);
    CHECK(nop && endsWith(fileOf(l, nop), "include_part.asm") && nop->line == 1);
    const calcu::debugger::ListingLine* data = lineAt(l, 0xC0CA);
    CHECK(data && data->line == 5 && data->bytes.size() == 15);
    const calcu::debugger::ListingLine* text = lineAt(l, 0xC0D9);
    CHECK(text && text->line == 6 && text->bytes.size() == 27);
    const calcu::debugger::ListingLine* jr = lineAt(l, 0xC0F4);
    CHECK(jr && jr->line == 7 && endsWith(fileOf(l, jr), "include_main.asm"));
    CHECK(l.symbols.count("helper") && l.symbols.at("helper") == 0xC0C8);
}

TEST(zasm_rom_dumper_against_its_symbol_table) {
    calcu::debugger::Listing l;
    std::string error;
    CHECK(load("zasm/pc1600-rom-dumper.lst", &l, &error));
    CHECK(l.warnings.empty());
    CHECK(l.lines.size() > 300);

    // Every listed byte is where zasm put it in the binary (loaded at C0C5).
    std::vector<uint8_t> image = calcu::testing::readBytes(kDir + "zasm/pc1600-rom-dumper.bin");
    bool same = image.size() > 2000;
    for (const auto& line : l.lines)
        for (size_t k = 0; k < line.bytes.size(); k++) {
            const size_t off = size_t(line.addr - 0xC0C5) + k;
            same = same && off < image.size() && image[off] == line.bytes[k];
        }
    CHECK(same);

    const std::string text = calcu::testing::readText(kDir + "zasm/pc1600-rom-dumper.lst");

    // zasm's own symbol table names each label's file:line. Wherever code
    // starts at a label's address, our walk must have put it at or just
    // after that line (the label may sit alone on its line).
    const std::regex sym(R"((\w+)\s*= \$([0-9A-F]{4}) =\s*\d+\s+CODE\s+pc1600-rom-dumper\.asm:(\d+))");
    int compared = 0, agreed = 0;
    for (auto it = std::sregex_iterator(text.begin(), text.end(), sym); it != std::sregex_iterator(); ++it) {
        const uint16_t addr = uint16_t(std::stoul((*it)[2].str(), nullptr, 16));
        const int line = std::stoi((*it)[3].str());
        const calcu::debugger::ListingLine* code = lineAt(l, addr);
        if (!code || (*it)[1].str() == "CODE") continue; // the segment, not a label
        compared++;
        if (code->line >= line && code->line <= line + 3) agreed++;
        else std::fprintf(stderr, "  %s @%04X: symbol line %d, placed at %d\n", (*it)[1].str().c_str(), addr, line, code->line);
    }
    CHECK(compared > 50);
    CHECK(agreed == compared);
}

TEST(zasm_runs_of_equal_bytes_and_segments) {
    // zasm lists a run of equal bytes as `401D: 00...`: the run goes on up to the next address, or the end of the
    // segment; the segment table is not read as symbols.
    calcu::debugger::Listing rom, drive;
    std::string error;
    CHECK(load("zasm/pc1600-bus-rom.lst", &rom, &error));
    const calcu::debugger::ListingLine* toktab = lineAt(rom, 0x4019);
    CHECK(toktab && toktab->line == 38 && toktab->bytes == std::vector<uint8_t>(0x39, 0x00));
    CHECK(load("zasm/hostdrive.lst", &drive, &error));
    const calcu::debugger::ListingLine* rest = lineAt(drive, 0x4234);
    CHECK(rest && rest->line == 472 && rest->bytes == std::vector<uint8_t>(0x8000 - 0x4234, 0xFF));
    CHECK(!drive.symbols.count("#CODE") && drive.symbols.count("_end") && drive.symbols.at("MODID") == 0x4000);
}

TEST(listing_symbols_file) {
    calcu::debugger::Listing l;
    std::string error;
    CHECK(calcu::debugger::loadSymbolFile(kDir + "symbols.sym", &l, &error));
    CHECK(l.symbols.size() == 3);
    CHECK(l.symbols.at("BANKSEL_1500") == 0x5808 && l.symbols.at("FIRMWARE_START") == 0x00C5);
    CHECK(!calcu::debugger::loadSymbolFile(kDir + "sdas-lh5801/memtest.asm", &l, &error));
}

TEST(listing_include_target) {
    CHECK(calcu::debugger::includeTarget("\t.include \"lib/math.asm\"") == "lib/math.asm");
    CHECK(calcu::debugger::includeTarget("#include \"a.inc\" ; x") == "a.inc");
    CHECK(calcu::debugger::includeTarget("  include 'b.s'") == "b.s");
    CHECK(calcu::debugger::includeTarget("; .include \"no.asm\"").empty());
    CHECK(calcu::debugger::includeTarget("\tld a,(hl)").empty());
}

// ── SourceMap ─────────────────────────────────────────────────────────────

TEST(listing_source_map) {
    calcu::debugger::Listing memtest;
    std::string error;
    CHECK(load("sdas-lh5801/memtest.rst", &memtest, &error));
    const std::string asmFile = memtest.files[0];
    std::vector<uint8_t> mem(65536, 0);
    std::vector<uint8_t> image = calcu::testing::readBytes("tests/fixtures/listings/sdas-lh5801/memtest_stock.bin");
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
    const int id = map.addLoaded(1, memtest, {}, 0x40C5, hi, "memtest.rst");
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
    CHECK(calcu::debugger::loadListingWithSymbols(debug::listingFormats(), {}, {}, {"/x/lh.sym"}, &lh, &warnings, reader) && warnings.empty());
    CHECK(calcu::debugger::loadListingWithSymbols(debug::listingFormats(), {}, {}, {"/x/z.sym", "/x/missing.sym"}, &z, &warnings, reader));
    CHECK(warnings.size() == 1 && lh.symbols.size() == 2 && z.symbols.size() == 1);
    calcu::debugger::Listing none;
    CHECK(!calcu::debugger::loadListingWithSymbols(debug::listingFormats(), {}, {}, {"/x/missing.sym"}, &none, &warnings, reader));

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
