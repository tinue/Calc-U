// The reader of the ROM sources (debugger/RomSource) on excerpts of
// Calc-U-SDK's cuasm sources (fixtures/rom-sources/, README.md there)
// and on a source with cuasm's debug info beside it
// (fixtures/rom-source-debug-info/), and the source map's bindings checked
// by line that hold them.
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "TempFolder.hpp"
#include "TestHarness.hpp"
#include "debugger/RomSource.hpp"
#include "files/Files.hpp"
#include "debugger/SourceMap.hpp"
#include "debugger/tests/ListingLookup.hpp"

namespace {

using calcu::debugger::test::lineAt;

using namespace calcu::debugger;

const std::string kDir = std::string(CALCU_DEBUGGER_FIXTURES) + "/rom-sources";
const std::string kDebugInfoDir = std::string(CALCU_DEBUGGER_FIXTURES) + "/rom-source-debug-info";

// The "dump" ROMLET.asm was made from.
std::vector<std::uint8_t> romletImage() {
    std::string problem;
    return calcu::files::readBytes(kDebugInfoDir + "/fresh/ROMLET.bin", &problem).value_or(std::vector<std::uint8_t>{});
}

} // namespace

TEST(rom_source_sc61860_lines_labels_md5) {
    const std::string path = kDir + "/pc1403h/PC1403-INTROM.asm";
    CHECK_EQ(romSourceMd5Of(path), std::string("ebc6b1f075881394720d70aa72043c9b"));
    Listing l;
    std::string error;
    CHECK(readRomSource(path, &l, &error));
    CHECK_EQ(l.files.size(), std::size_t(1));
    const ListingLine* lia = lineAt(l, 0x0002);   // lia 0x01  ; 0002  0201
    CHECK(lia && lia->line == 11 && lia->bytes == (std::vector<std::uint8_t>{0x02, 0x01}));
    CHECK(l.symbols.count("RESET") && l.symbols.at("RESET") == 0x0000);
    CHECK(l.symbols.count("L0008") && l.symbols.at("L0008") == 0x0008);
    CHECK(!l.symbols.count("LCD_RAM"));   // a constant, no label
}

TEST(rom_source_lh5801_data_lines_and_constants_left_out) {
    Listing l;
    std::string error;
    const std::string path = kDir + "/pc1500/PC-1500-A04.asm";
    CHECK_EQ(romSourceMd5Of(path), std::string("8ebec8b0ef358645df14807c31df7d06"));
    CHECK(readRomSource(path, &l, &error));
    CHECK(lineAt(l, 0xC000) == nullptr);   // .db 0x55: data
    CHECK(l.symbols.count("ST_MAIN_ROM") && l.symbols.at("ST_MAIN_ROM") == 0xC000);
    const ListingLine* pop = lineAt(l, 0xC001);   // pop u  ; C001  fd2a
    CHECK(pop && pop->bytes == (std::vector<std::uint8_t>{0xFD, 0x2A}));
    const ListingLine* lda = lineAt(l, 0xC00E);
    CHECK(lda && lda->line == 47 && lda->bytes.size() == 3);
    CHECK(l.symbols.count("SAVEVARPTR") && l.symbols.at("SAVEVARPTR") == 0xC00E);
    CHECK(!l.symbols.count("KATACHAR"));
}

TEST(rom_source_z80_db_dw_and_constant) {
    Listing l;
    std::string error;
    const std::string path = kDir + "/pc1600/PC1600-P0-B0.asm";
    CHECK_EQ(romSourceMd5Of(path), std::string("404bf6f2df489e09649167078acd9a25"));
    CHECK(readRomSource(path, &l, &error));
    CHECK(!l.symbols.count("P_LH10"));   // `P_LH10 = 0x10`
    CHECK(l.symbols.count("RST08") && l.symbols.at("RST08") == 0x0008);
    CHECK(lineAt(l, 0x0011) == nullptr);   // .db
    CHECK(lineAt(l, 0x0016) == nullptr);   // .dw after rst 0x18
    const ListingLine* jp = lineAt(l, 0x0002);
    CHECK(jp && jp->bytes == (std::vector<std::uint8_t>{0xC3, 0x23, 0x03}));
    const ListingLine* ld = lineAt(l, 0x000B);   // ld de, (CRSRY)
    CHECK(ld && ld->line == 19);
}

// Labels as cuasm writes them: several on a line, indented, local ones
// under the global label before them; a constant `?=` too.
TEST(rom_source_cuasm_labels_and_constants) {
    Listing l;
    parseRomSource("x.asm",
                   {"; MD5 404bf6f2df489e09649167078acd9a25", "\t.cpu z80", "N ?= 3  ; 0000  00",
                    "COPY: ENTRY:  ld a, b   ; 0000  78", ".loop:\tdjnz .loop  ; 0001  10fe",
                    "  INNER:", "\t.ds 2  ; 0003  0000", "\tret  ; 0005  c9", "  .done: ret  ; 0006  c9",
                    "COPY.far: nop  ; 0007  00"},
                   &l);
    CHECK_EQ(l.lines.size(), std::size_t(5));
    CHECK(l.symbols.count("COPY") && l.symbols.at("COPY") == 0x0000);
    CHECK(l.symbols.count("ENTRY") && l.symbols.at("ENTRY") == 0x0000);
    CHECK(l.symbols.count("ENTRY.loop") && l.symbols.at("ENTRY.loop") == 0x0001);
    CHECK(l.symbols.count("INNER") && l.symbols.at("INNER") == 0x0003);   // over the .ds
    CHECK(lineAt(l, 0x0003) == nullptr);
    CHECK(l.symbols.count("INNER.done") && l.symbols.at("INNER.done") == 0x0006);
    CHECK(l.symbols.count("COPY.far") && l.symbols.at("COPY.far") == 0x0007);
    CHECK(!l.symbols.count("N"));
    CHECK(lineAt(l, 0x0006) && lineAt(l, 0x0006)->line == 9);
}

TEST(rom_source_md5_header_forms_and_none) {
    CHECK_EQ(romSourceMd5({"; x", "; Image: dumps/a.bin  (16384 bytes at 4000), MD5 6D5A89E8C84AF6DB69266BEE8CE7D66F"}),
             std::string("6d5a89e8c84af6db69266bee8ce7d66f"));
    CHECK_EQ(romSourceMd5({"; ROM file: x.BIN  (MD5 404bf6f2df489e09649167078acd9a25)"}),
             std::string("404bf6f2df489e09649167078acd9a25"));
    CHECK(romSourceMd5({"; MD5 404bf6"}).empty());   // too short
    std::vector<std::string> late(20, "; nothing");
    late.push_back("; MD5 404bf6f2df489e09649167078acd9a25");
    CHECK(romSourceMd5(late).empty());   // only the header counts
    Listing l;
    std::string error;
    CHECK(!readRomSource(kDir + "/README.md", &l, &error));
}

TEST(rom_source_folders_searched_recursively) {
    std::vector<std::string> problems;
    const std::vector<std::string> found = findRomSources({kDir, kDir + "/no-such-folder"}, &problems);
    CHECK_EQ(found.size(), std::size_t(5));
    CHECK_EQ(problems.size(), std::size_t(1));
}

TEST(rom_source_in_a_folder_beyond_ascii) {
    calcu::testing::TempFolder t("rom-source-folder");
    const auto dir = t.path() / calcu::files::toPath("J\xC3\xBCrgen \xE3\x83\xA1");
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "a.asm", std::ios::binary) << "; MD5 404bf6f2df489e09649167078acd9a25\n";
    std::ofstream(dir / calcu::files::toPath("\xE3\x83\xA1.\xE3\x83\xA2"), std::ios::binary) << "x";
    std::vector<std::string> problems;
    const std::vector<std::string> found = findRomSources({calcu::files::fromPath(dir)}, &problems);
    CHECK(problems.empty());
    CHECK_EQ(found.size(), std::size_t(1));
    if (found.empty()) return;
    CHECK_EQ(found[0], calcu::files::fromPathNative((dir / "a.asm").lexically_normal()));
    CHECK_EQ(romSourceMd5Of(found[0]), std::string("404bf6f2df489e09649167078acd9a25"));
    std::vector<std::string> lines;
    CHECK(diskReader()(found[0], &lines) && lines.size() == 1);
}

// With the image given and the .dbg.json usable, the listing is cuasm's:
// every line, the data line too, and the labels without the constants.
TEST(rom_source_from_debug_info) {
    const std::string path = kDebugInfoDir + "/fresh/ROMLET.asm";
    CHECK_EQ(romSourceDebugInfoPath(path), kDebugInfoDir + "/fresh/ROMLET.dbg.json");
    const std::vector<std::uint8_t> image = romletImage();
    CHECK_EQ(image.size(), std::size_t(16));
    CHECK_EQ(romSourceMd5Of(path), std::string("cf030207f21d51b645cc59b75cccb629"));
    Listing l;
    std::string error, note;
    CHECK(readRomSource(path, &l, &error, {image.data(), image.size()}, &note));
    CHECK(note.empty());
    CHECK_EQ(l.format, std::string("cuasm"));
    CHECK_EQ(l.files.size(), std::size_t(1));
    CHECK_EQ(l.files[0], calcu::debugger::absolutePath(path));
    CHECK_EQ(l.lines.size(), std::size_t(8));
    const ListingLine* lia = lineAt(l, 0x0002);   // lia 0x01  ; 0002  0201
    CHECK(lia && lia->line == 9 && lia->bytes == (std::vector<std::uint8_t>{0x02, 0x01}));
    const ListingLine* table = lineAt(l, 0x000C);   // .db: data, mapped now
    CHECK(table && table->line == 17 && table->bytes == (std::vector<std::uint8_t>{0x55, 0xAA, 0x01, 0x02}));
    CHECK(l.symbols.count("RESET") && l.symbols.at("RESET") == 0x0000);
    CHECK(l.symbols.count("LOOP") && l.symbols.at("LOOP") == 0x0008);
    CHECK(l.symbols.count("TABLE") && l.symbols.at("TABLE") == 0x000C);
    CHECK(!l.symbols.count("LCD_STAT"));   // a constant
    // Without the image: the comments, code lines only.
    CHECK(readRomSource(path, &l, &error));
    CHECK_EQ(l.format, std::string("rom-source"));
    CHECK(lineAt(l, 0x0002) && lineAt(l, 0x0002)->line == 9);
    CHECK(lineAt(l, 0x000C) == nullptr);
}

// A .dbg.json the source was edited after, or of another image, is no
// error: the comments give the lines, and the note says why.
TEST(rom_source_stale_debug_info_falls_back_to_comments) {
    std::vector<std::uint8_t> image = romletImage();
    Listing l;
    std::string error, note;
    CHECK(readRomSource(kDebugInfoDir + "/stale/ROMLET.asm", &l, &error, {image.data(), image.size()}, &note));
    CHECK_EQ(l.format, std::string("rom-source"));
    CHECK(lineAt(l, 0x0002) && lineAt(l, 0x0002)->line == 10);   // one line further down than the .dbg.json says
    CHECK(lineAt(l, 0x000C) == nullptr);
    CHECK(note.find("ROMLET.dbg.json") != std::string::npos && note.find("changed") != std::string::npos);

    image[1] ^= 0xFF;   // another dump
    note.clear();
    CHECK(readRomSource(kDebugInfoDir + "/fresh/ROMLET.asm", &l, &error, {image.data(), image.size()}, &note));
    CHECK_EQ(l.format, std::string("rom-source"));
    CHECK(note.find("ROM image") != std::string::npos);
    std::string why;
    CHECK(!readRomSourceDebugInfo(kDebugInfoDir + "/fresh/ROMLET.asm", {image.data(), image.size() - 1}, &l, &why));

    // No .dbg.json: no note.
    note.clear();
    CHECK(readRomSource(kDir + "/pc1403h/PC1403-INTROM.asm", &l, &error, {image.data(), image.size()}, &note));
    CHECK(note.empty());
}

// A binding checked by line never goes stale; each line shows only while
// its bytes are in memory.
TEST(source_map_checked_by_line) {
    Listing l;
    std::string error;
    CHECK(readRomSource(kDir + "/pc1403h/PC1403-INTROM.asm", &l, &error));
    std::map<std::uint16_t, std::uint8_t> memory = {{0x0000, 0x4E}, {0x0001, 0xE0}, {0x0002, 0x02}, {0x0003, 0x99}};
    const CodePeek peek = [&memory](int, std::uint16_t a, std::uint8_t* v) {
        auto it = memory.find(a);
        if (it == memory.end()) return false;
        *v = it->second;
        return true;
    };
    SourceMap map;
    const int id = map.addStatic(1, l, {}, "introm", /*checkLines=*/true);
    CHECK(map.verify(id, {}, peek) > 0);
    CHECK(!map.binding(id)->stale);
    SourceLocation loc;
    CHECK(map.lookup(1, 0x0000, {}, &loc, peek) && loc.line == 10);
    CHECK(!map.lookup(1, 0x0002, {}, &loc, peek));   // 02 99, not 02 01
    // The nearest label at or below, within reach.
    std::uint16_t at = 0;
    std::string name;
    CHECK(map.labelAtOrBefore(1, 0x000A, 0x100, {}, &at, &name) && at == 0x0008 && name == "L0008");
    CHECK(!map.labelAtOrBefore(1, 0x000A, 1, {}, &at, &name));
    CHECK(!map.labelAtOrBefore(2, 0x000A, 0x100, {}, &at, &name));
}

// In a bank window an address has a name per bank: with a bank match the
// name comes from the binding whose bank is in now (the SC61860's 4006 is
// V08_02 in bank 08, V09_02 in bank 09).
TEST(symbol_at_by_the_bank_in_now) {
    auto bankListing = [](const std::string& label) {
        Listing l;
        l.format = "symbols";
        l.symbols[label] = 0x4006;
        return l;
    };
    auto bank = [](const std::string& value) {
        Qualifier q;
        q.fields.push_back({"bank", value, "bank " + value});
        return q;
    };
    SourceMap map;
    map.addStatic(1, bankListing("V08_02"), bank("0x08"), "bank08");
    map.addStatic(1, bankListing("V09_02"), bank("0x09"), "bank09");
    std::string now = "0x09";
    const BankMatch match = [&now](int, const Qualifier& k, std::uint16_t) {
        return k.fields.empty() || k.fields.front().value == now;
    };
    CHECK_EQ(map.symbolAt(1, 0x4006, match), std::string("V09_02"));
    now = "0x08";
    CHECK_EQ(map.symbolAt(1, 0x4006, match), std::string("V08_02"));
    now = "0x0a";
    CHECK_EQ(map.symbolAt(1, 0x4006, match), std::string());
    CHECK(!map.symbolAt(1, 0x4006).empty());   // no match: any bank's
}

// A loaded program names only its own addresses: the equates its include
// brings (a ROM entry, the CPU's internal RAM) neither hide the ROM's
// labels nor name ROM addresses, and still resolve by name.
TEST(loaded_program_labels_only_its_range) {
    Listing rom;
    rom.format = "symbols";
    rom.symbols["ROM_START"] = 0x0002;
    rom.symbols["SHOWTEXT"] = 0x1D58;
    Listing program;
    program.format = "symbols";
    program.symbols["A"] = 0x0002;          // internal RAM, from the include
    program.symbols["XREG"] = 0x0010;
    program.symbols["SHOW"] = 0x1D58;       // a ROM entry under another name
    program.symbols["START"] = 0xE030;
    SourceMap map;
    map.addStatic(1, rom, {}, "rom");
    map.addLoaded(1, program, {}, 0xE030, 0xE04F, "program");
    CHECK_EQ(map.symbolAt(1, 0x0002), std::string("ROM_START"));
    CHECK_EQ(map.symbolAt(1, 0x1D58), std::string("SHOWTEXT"));
    CHECK_EQ(map.symbolAt(1, 0x0010), std::string());
    CHECK_EQ(map.symbolAt(1, 0xE030), std::string("START"));
    std::uint16_t at = 0;
    std::string name;
    CHECK(map.labelAtOrBefore(1, 0x0012, 0x100, {}, &at, &name) && at == 0x0002 && name == "ROM_START");
    std::uint16_t value = 0;
    CHECK(map.symbolValue("XREG", &value) && value == 0x0010);
}
