// The program loader on the real ROM, through the harness: each listing of
// tests/fixtures/pc1403/ loaded with `open` leaves the program area the ROM
// stored when its lines were typed (*.ram.bin, from FF01 to FF03 with both
// markers); the tape images load as their listings; a loaded program runs
// and LISTs; the password of an ID 71 image is stored as PASS stores it;
// CSAVE M code goes to its address and runs; a preset's `program:`, its
// listing written in the preset (text:) loaded as the ROM stores it; the
// refusals. The PC-1401 and PC-1402: the listings of tests/fixtures/pc1401/
// as their ROM stored them (from 46E1 to 46E3), a program that runs, its
// password, code in their RAM, a PC-1403 program refused. The PC-1360: the
// listings of tests/fixtures/pc1360/ on its card (from FFD7 to FFD9), its
// own tapes (ID 72, 73), code on the card and refused below it, an 8 KB
// card's RAM, a preset with a card of 32 KB and of 8 KB. The PC-1421, the
// PC-1261 and the PC-1460: the listings of their fixtures as their ROM stored
// them, saved and loaded back; every keyword of the ROM's tables typed and
// stored as its token; code and assembly sources. Skipped without roms/.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "HarnessRun1403.hpp"
#include "Program/ProgramFile.hpp"
#include "Program/ProgramLoader.hpp"
#include "Program/ProgramMemory.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "harness/HarnessHost.hpp"
#include "harness/Run.hpp"
#include "opening/OpenRequest.hpp"
#include "opening/ProgramFileKind.hpp"
#include "testing/Files.hpp"
#include "testing/TempFolder.hpp"

namespace {

const std::string kFixtures = "sc61860/tests/fixtures/pc1403/";
const std::string kFixtures1401 = "sc61860/tests/fixtures/pc1401/";

using c1403::test::has;
using c1403::test::Run;
using calcu::testing::readBytes;
using calcu::testing::writeBytes;
using calcu::testing::writeText;

std::vector<std::uint8_t> peek(Run& r, unsigned address, unsigned count) {
    char cmd[64];
    std::snprintf(cmd, sizeof cmd, "peek SC61860 memory 0x%04X %u", address, count);
    const std::string reply = r.line(cmd);
    std::vector<std::uint8_t> out;
    for (std::size_t at = reply.find(": 0x"); at != std::string::npos; at = reply.find(": 0x", at + 1))
        out.push_back(static_cast<std::uint8_t>(std::stoul(reply.substr(at + 4, 2), nullptr, 16)));
    return out;
}

unsigned peek16(Run& r, unsigned address) {
    const std::vector<std::uint8_t> b = peek(r, address, 2);
    return b.size() == 2 ? b[0] | (b[1] << 8) : 0;
}

// The program area from the start to the end pointer, markers included
// (the PC-1403's pointers FF01 and FF03, the PC-1401's 46E1 and 46E3).
std::vector<std::uint8_t> programArea(Run& r, unsigned startPointer = 0xFF01) {
    const unsigned start = peek16(r, startPointer), end = peek16(r, startPointer + 2);
    return end >= start ? peek(r, start, end - start + 1) : std::vector<std::uint8_t>{};
}

// `code` as SAVE M writes it to a CE-140F disk (.ce140f.bin): its 16-byte
// header (byte 1: 20 the PC-1403's, 30 the PC-1360's), `entry` 0 for none.
std::vector<std::uint8_t> diskFile(const std::vector<std::uint8_t>& code, unsigned load, unsigned entry, std::uint8_t id = 0x20) {
    const auto lo = [](std::size_t v) { return static_cast<std::uint8_t>(v & 0xFF); };
    const auto hi = [](std::size_t v) { return static_cast<std::uint8_t>(v >> 8 & 0xFF); };
    std::vector<std::uint8_t> f{0xFF, id, 0, 0, 0x10, lo(code.size()), hi(code.size()), 0,
                                lo(load), hi(load), 0, lo(entry), hi(entry), 0, 0, 0x0F};
    f.insert(f.end(), code.begin(), code.end());
    return f;
}

// RTN, then the code that stores 5A at `target`: only a CALL of its second
// byte does.
std::vector<std::uint8_t> storeBehindRtn(unsigned target) {
    return {0x37, 0x10, static_cast<std::uint8_t>(target >> 8), static_cast<std::uint8_t>(target), 0x02, 0x5A, 0x52, 0x37};
}

// Into PRO (from RUN after the boot) or back.
void modeKey(Run& r) {
    CHECK(r.done("key basic"));
    CHECK(r.done("wait"));
}

} // namespace

TEST(loader_listings_store_what_the_rom_stores) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    for (const char* name : {"keywords", "abbrev", "quirks", "program"}) {
        Run r;
        if (!c1403::test::ready(r, "PC-1403H")) return;
        CHECK_EQ(r.line("open " + kFixtures + name + ".bas"),
                 "done 1\nfile-kind " + std::string(name) + ".bas basic-program\n");
        const std::vector<std::uint8_t> want = readBytes(kFixtures + name + ".ram.bin");
        CHECK(!want.empty());
        if (programArea(r) != want) {
            std::fprintf(stderr, "  %s: the program area differs from %s.ram.bin\n", name, name);
            CHECK(false);
        }
        CHECK_EQ(peek16(r, 0xFF01), 0x8030u);
        CHECK_EQ(peek16(r, 0xFF05), 0x8030u);   // MERGE: the start, as after typing
    }
}

// The PC-1403's BASIC area starts at E030; the lines are the same.
TEST(loader_pc1403_listing) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, "PC-1403")) return;
    CHECK(r.done("open " + kFixtures + "program.bas"));
    CHECK(programArea(r) == readBytes(kFixtures + "program.ram.bin"));
    CHECK_EQ(peek16(r, 0xFF01), 0xE030u);
}

// A listing that lines its statements up in a column (several spaces after
// the line number, lowercase keywords) is a listing too: it loads the lines
// of its plain form.
TEST(loader_padded_listing) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-padded");
    const std::string plain = tmp.str() + "/plain.bas";
    const std::string padded = tmp.str() + "/padded.bas";
    const std::string a = "10 REM Black Jack\n20 CLEAR :WAIT 50:PRINT \"HI\"\n100 FOR I=1 TO 3:NEXT I\n";
    const std::string b = "10    rem Black Jack\n20    clear :wait 50:print \"HI\"\n100   for I=1 to 3:next I\n";
    writeText(plain, a);
    writeText(padded, b);
    Run fromPlain;
    if (!c1403::test::ready(fromPlain, "PC-1403H")) return;
    CHECK(fromPlain.done("open " + plain));
    Run fromPadded;
    if (!c1403::test::ready(fromPadded, "PC-1403H")) return;
    CHECK_EQ(fromPadded.line("open " + padded), "done 1\nfile-kind padded.bas basic-program\n");
    CHECK(programArea(fromPadded).size() > 2);
    CHECK(programArea(fromPadded) == programArea(fromPlain));
}

// A tape image loads the lines its listing gives. PocketTools, which made
// these images, drops the space after REM that the ROM keeps (the
// fixtures' README): the listing is compared without it.
TEST(loader_tape_images_load_their_listings) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    for (const char* name : {"TEST64", "TEST65", "CHRONO"}) {
        std::vector<std::uint8_t> bas = readBytes(kFixtures + "tap/" + name + ".bas");
        std::string text(bas.begin(), bas.end());
        for (std::size_t at = text.find("REM "); at != std::string::npos; at = text.find("REM ", at)) text.erase(at + 3, 1);
        const std::string listing = tmp.str() + "/" + name + ".bas";
        writeText(listing, text);

        Run fromListing;
        if (!c1403::test::ready(fromListing, "PC-1403H")) return;
        CHECK(fromListing.done("open " + listing));
        Run fromTape;
        if (!c1403::test::ready(fromTape, "PC-1403H")) return;
        CHECK_EQ(fromTape.line("open " + kFixtures + "tap/" + name + ".tap"),
                 "done 1\nfile-kind " + std::string(name) + ".tap basic-program\n");
        const std::vector<std::uint8_t> a = programArea(fromTape);
        CHECK(a.size() > 2);
        if (a != programArea(fromListing)) {
            std::fprintf(stderr, "  %s.tap: the program area differs from its listing's\n", name);
            CHECK(false);
        }
        CHECK_EQ(fromTape.line("list-basic") == fromListing.line("list-basic"), true);
    }
}

// A loaded program LISTs and RUNs on the ROM.
TEST(loader_loaded_program_lists_and_runs) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    CHECK(r.done("open " + kFixtures + "tap/TEST64.tap"));
    modeKey(r);   // RUN
    CHECK(r.done("type RUN"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect TEST OK"), std::string("done\n"));
    CHECK(r.done("key enter"));
    CHECK(r.done("wait"));
    modeKey(r);   // PRO
    CHECK(r.done("type LIST"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect 10:REM AAAA"), std::string("done\n"));
}

// ID 71: the password as PASS "AB" stores it (FF09 F5, the characters, 00s;
// FF14 bit 5); a program without one clears it.
TEST(loader_password_of_a_tape_image) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    CHECK(r.done("open " + kFixtures + "tap/TEST64-PASS.tap"));
    CHECK(peek(r, 0xFF09, 8) == (std::vector<std::uint8_t>{0xF5, 'A', 'B', 0, 0, 0, 0, 0}));
    CHECK((peek(r, 0xFF14, 1).at(0) & 0x20) != 0);
    modeKey(r);   // RUN: the program runs, protected or not
    CHECK(r.done("type RUN"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect TEST OK"), std::string("done\n"));
    CHECK(r.done("key enter"));
    CHECK(r.done("wait"));
    CHECK(r.done("open " + kFixtures + "tap/TEST64.tap"));
    CHECK(peek(r, 0xFF09, 8) == std::vector<std::uint8_t>(8, 0));
    CHECK((peek(r, 0xFF14, 1).at(0) & 0x20) == 0);
}

// CSAVE M (sde convert --start-address E030 of store5a.bin): LIDP &E100,
// LIA &5A, STD, RTN at E030; CALL &E030 stores 5A at E100.
TEST(loader_machine_code_goes_to_its_address_and_runs) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    CHECK_EQ(r.line("open " + kFixtures + "store5a.tap"), std::string("done 1\nfile-kind store5a.tap machine-code-program\n"));
    CHECK(peek(r, 0xE030, 7) == readBytes(kFixtures + "store5a.bin"));
    CHECK_EQ(peek16(r, 0xFF03), 0x8031u);   // the BASIC area as it was
    modeKey(r);   // RUN
    CHECK(r.done("type CALL &E030"));
    CHECK(r.done("wait"));
    CHECK(peek(r, 0xE100, 1) == std::vector<std::uint8_t>{0x5A});
}

// A disk file loads on every model, one without a drive too, under any name;
// its header's start address is the CALL, and `run` starts it there. Without
// one only the guess at the first byte is given, and nothing is started.
TEST(loader_disk_file_names_its_start) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    struct Case {
        const char* model;
        unsigned load;
        std::uint8_t id;
    };
    for (const Case& c : {Case{"PC-1403H", 0xE030, 0x20}, Case{"PC-1401", 0x3900, 0x20}, Case{"PC-1421", 0x3900, 0x30},
                          Case{"PC-1360", 0xE030, 0x30}}) {
        if (std::string(c.model) == "PC-1360" && !c1403::test::romsFor(c1403::kPc1360)) continue;
        calcu::testing::TempFolder tmp("c1403-disk-file");
        Run r;
        if (!c1403::test::ready(r, c.model)) return;
        const unsigned target = c.load + 0x100;
        const std::vector<std::uint8_t> code = storeBehindRtn(target);
        const std::string file = tmp.str() + "/STORE", load = c1403::program::hex(c.load), entry = c1403::program::hex(c.load + 1);
        writeBytes(file, diskFile(code, c.load, c.load + 1, c.id));
        CHECK_EQ(r.line("open " + file), std::string("done 1\nfile-kind STORE machine-code-program\n"));
        CHECK(peek(r, c.load, 8) == code);
        const std::string kind = r.line("program-kind " + file);
        CHECK(has(kind, "kind: code-sc61860\n") && has(kind, "load: " + load + "\n") && has(kind, "start: " + entry + "\n"));
        CHECK(has(kind, "length: 8\n"));

        CHECK(c1403::test::mode(r, "RUN"));
        const std::string run = r.line("load-code " + file + " run");
        CHECK(has(run, "start: CALL " + entry + "\n") && has(run, "auto-run address from the file header"));
        CHECK(has(run, "started: yes\n"));
        CHECK(peek(r, target, 1) == std::vector<std::uint8_t>{0x5A});

        writeBytes(file, diskFile(code, c.load, 0, c.id));
        CHECK(has(r.line("program-kind " + file), "start: none\n"));
        const std::string none = r.line("load-code " + file + " run");
        CHECK(has(none, "maybe CALL " + load + " does work.") && has(none, "started: no\n"));
    }
}

// `address=` moves the code; the header's start address stays, as on the
// PC-1600.
TEST(loader_disk_file_at_another_address) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-disk-file");
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    const std::vector<std::uint8_t> code = storeBehindRtn(0xE100);
    writeBytes(tmp.str() + "/S.BIN", diskFile(code, 0xE030, 0xE031));
    const std::string reply = r.line("load-code " + tmp.str() + "/S.BIN address=E200");
    CHECK(has(reply, "range: &E200-&E207\n") && has(reply, "start: CALL &E031\n"));
    CHECK(peek(r, 0xE200, 8) == code);
}

// A disk file that ends too early is refused, its header never loaded as
// code; without a program's name it is no program.
TEST(loader_cut_disk_file_is_refused) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-disk-file");
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    std::vector<std::uint8_t> cut = diskFile(storeBehindRtn(0xE100), 0xE030, 0xE031);
    cut.pop_back();
    const std::vector<std::uint8_t> before = peek(r, 0xE030, 8);
    const std::string bin = tmp.str() + "/CUT.BIN";
    writeBytes(bin, cut);
    for (const std::string& line : {"open " + bin, "load-code " + bin, "load-code " + bin + " address=E030"})
        CHECK(has(r.line(line), "The file is damaged: it ends before the length its header gives."));
    CHECK(has(r.line("program-kind " + bin), "damaged: yes\n"));
    CHECK(peek(r, 0xE030, 8) == before);
    writeBytes(tmp.str() + "/CUT", cut);
    CHECK(!has(r.line("open " + tmp.str() + "/CUT"), "file-kind"));
}

// A source for the PC-1401 names its start with .entry; a preset's
// `program:` starts it, once its keys have chosen RUN mode.
TEST(loader_pc1401_source_with_an_entry) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1401-entry");
    Run r;
    if (!c1403::test::ready(r, "PC-1401")) return;
    const std::string source = std::filesystem::absolute(tmp.str() + "/store.asm").generic_string();
    writeText(source, ".cpu sc61860\n.machine pc1401\n.entry GO\n.org 0x3900\n        rtn\n"
                      "GO:     lidp 0x3A00\n        lia 0x5A\n        std\n        rtn\n");
    const std::string reply = r.line("load-code " + source);
    CHECK(has(reply, "start: CALL &3901\n") && has(reply, "started: no\n"));
    CHECK(peek(r, 0x3900, 8) == storeBehindRtn(0x3A00));
    CHECK(peek(r, 0x3A00, 1) != std::vector<std::uint8_t>{0x5A});
    const std::string preset = tmp.str() + "/entry.pc1401";
    writeText(preset, "format-version: 2\nmodel: PC-1401\nkeys:\n  - key: basic\nprogram:\n  file: " +
                          source + "\n");
    CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
    CHECK(r.done("wait"));   // the preset ends when the CALL is typed
    CHECK(peek(r, 0x3A00, 1) == std::vector<std::uint8_t>{0x5A});
}

TEST(loader_refusals) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    Run r;
    if (!c1403::test::ready(r, "PC-1403")) return;
    // E030 is RAM on the PC-1403 too; 8100 is not.
    CHECK(has(r.line("open " + kFixtures + "store5a.bin"),
              "refused: store5a.bin: Machine code without a header needs the address it goes to."));
    const std::string preset = tmp.str() + "/code.pc1403";
    const std::string bin = std::filesystem::absolute(kFixtures + "store5a.bin").generic_string();
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1403\nkeys:\n  - key: enter\nprogram:\n  file: " << bin << "\n  address: 0x8100\n";
    }
    CHECK(has(r.line("preset " + preset), "The code (&8100-&8106) does not fit into the RAM (&E000-&FFFF)."));
    // A damaged tape image: one body byte changed, its checksum no longer matches.
    std::vector<std::uint8_t> tap = readBytes(kFixtures + "tap/TEST64.tap");
    tap[20] ^= 0x01;
    writeBytes(tmp.str() + "/BAD.tap", tap);
    CHECK(has(r.line("open " + tmp.str() + "/BAD.tap"), "refused: BAD.tap: The tape image is damaged: "));
    // A file of a PC-1500 is not a PC-1403 program.
    writeText(tmp.str() + "/text.bas", "hello\n");
    CHECK(has(r.line("open " + tmp.str() + "/text.bas"), "refused: text.bas: "));
    // Nothing was written by the refusals.
    CHECK_EQ(peek16(r, 0xFF03), 0xE031u);
}

// The harness's program commands: what a file is, BASIC and code loaded
// with the arguments the PC-1403 takes (an address; no length, no cpu).
TEST(loader_harness_program_commands) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    const std::string tap = kFixtures + "store5a.tap", bin = kFixtures + "store5a.bin";
    const std::string kind = r.line("program-kind " + tap);
    CHECK(has(kind, "load: &E030\n") && has(kind, "length: 7\n"));
    const std::string loaded = r.line("load-code " + bin + " address=E030");
    CHECK(has(loaded, "range: ") && has(loaded, "started: no\n"));
    CHECK(peek(r, 0xE030, 7) == readBytes(bin));
    CHECK_EQ(r.line("load-code " + bin),
             "refused: " + bin + ": Machine code without a header needs the address it goes to.\n");
    CHECK_EQ(r.line("load-code " + bin + " address=E030 cpu=z80"), std::string("refused: unknown argument cpu=z80\n"));
    CHECK_EQ(r.line("load-code " + bin + " address=E030 length=7"), std::string("refused: unknown argument length=7\n"));
    CHECK_EQ(r.line("load-basic " + kFixtures + "tap/CHRONO.tap"), std::string("done\n"));
    CHECK(programArea(r).size() > 2);
}

// A file of another machine is named by what it is, in the words the 1600
// uses for it too (sharpdx::words).
TEST(loader_names_a_file_of_another_machine) {
    // A PC-1600 header: Z-80 code (RET) at &C100.
    const std::vector<std::uint8_t> pc1600 = {0xFF, 0x10, 0x00, 0x00, 0x10, 0x01, 0x00, 0x00, 0x00,
                                              0xC1, 0x00, 0x00, 0xC1, 0x00, 0x00, 0x0F, 0xC9};
    using c1403::program::Wanted;
    CHECK_EQ(c1403::program::read(pc1600, Wanted::Code, c1403::kPc1403Basic).refusal,
             std::string("This file holds a PC-1600 file, not PC-1403 machine code."));
    CHECK_EQ(c1403::program::read(pc1600, Wanted::Basic, c1403::kPc1403Basic).refusal,
             std::string("This file holds a PC-1600 file, not a PC-1403 BASIC program."));
    CHECK_EQ(c1403::program::read({}, Wanted::Basic, c1403::kPc1403Basic).refusal, std::string("The file is empty."));
}

// A bare program image (.img): the lines, here with their markers.
TEST(loader_bare_image) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    writeBytes(tmp.str() + "/quirks.img", readBytes(kFixtures + "quirks.ram.bin"));
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    CHECK_EQ(r.line("open " + tmp.str() + "/quirks.img"), std::string("done 1\nfile-kind quirks.img basic-program\n"));
    CHECK(programArea(r) == readBytes(kFixtures + "quirks.ram.bin"));
}

// A preset's program: after the boot's ENTER (ENTER at MEMORY ALL CLEAR
// would clear it again); then saved as a tape image and a listing, which
// load back to the same program area.
TEST(loader_preset_program_and_save) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    const std::string preset = tmp.str() + "/prog.pc1403h";
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1403H\nkeys:\n  - key: enter\nprogram:\n  file: "
          << std::filesystem::absolute(kFixtures + "program.bas").generic_string() << "\n";
    }
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
    const std::vector<std::uint8_t> want = readBytes(kFixtures + "program.ram.bin");
    CHECK(programArea(r) == want);
    CHECK(r.done("c1403 save-basic " + tmp.str() + "/SAVED.tap"));
    CHECK(r.done("c1403 save-basic " + tmp.str() + "/saved.bas"));
    for (const char* file : {"/SAVED.tap", "/saved.bas"}) {
        Run back;
        if (!c1403::test::ready(back, "PC-1403H")) return;
        CHECK(back.done("open " + tmp.str() + file));
        CHECK(programArea(back) == want);
    }
    // address: goes with code only.
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1403H\nprogram:\n  file: "
          << std::filesystem::absolute(kFixtures + "program.bas").generic_string() << "\n  address: 0xE030\n";
    }
    CHECK(has(r.line("check-preset " + preset), "address: goes with machine code; program.bas is BASIC."));
}

namespace {

// A preset of `model` that answers MEMORY ALL CLEAR and then has the
// program block `program`; the program block is on line 5.
std::string programPreset(const std::string& folder, const std::string& model, const std::string& program) {
    const std::string path = folder + "/program." + (model == "PC-1403H" ? "pc1403h" : "pc1403");
    std::ofstream p(path);
    p << "format-version: 2\nmodel: " << model << "\nkeys:\n  - key: enter\n" << program;
    return path;
}

// The lines of a listing as a `text:` block.
std::string textBlock(const std::string& listing) {
    const std::vector<std::uint8_t> bytes = readBytes(listing);
    std::string out = "program:\n  text: |\n";
    std::string line;
    for (char c : std::string(bytes.begin(), bytes.end())) {
        if (c == '\n') {
            out += "    " + line + "\n";
            line.clear();
        } else if (c != '\r') {
            line += c;
        }
    }
    if (!line.empty()) out += "    " + line + "\n";
    return out;
}

} // namespace

// A listing in a preset (text:) loads as the same listing in a file: the
// program area the ROM stored when the fixture's lines were typed, on both
// models, in CAL mode as the machine boots (no mode key: a load needs none).
TEST(loader_preset_text_loaded) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    const std::vector<std::uint8_t> want = readBytes(kFixtures + "program.ram.bin");
    for (const char* model : {"PC-1403H", "PC-1403"}) {
        Run r;
        CHECK(r.server != nullptr);
        if (!r.server) return;
        CHECK_EQ(r.line("preset " + programPreset(tmp.str(), model, textBlock(kFixtures + "program.bas"))),
                 std::string("done\n"));
        if (programArea(r) != want) {
            std::fprintf(stderr, "  %s: the program area differs from program.ram.bin\n", model);
            CHECK(false);
        }
    }
}

// What the section does not take is told when the preset is read, with
// its line: length: and typed: are no fields on the 1403, and a text:
// that is no listing is refused as a file of plain text is.
TEST(loader_preset_read_refusals) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    const std::string bin = std::filesystem::absolute(kFixtures + "store5a.bin").generic_string();
    const std::string length =
        programPreset(tmp.str(), "PC-1403H", "program:\n  file: " + bin + "\n  address: 0xE030\n  length: 7\n");
    CHECK(has(r.line("check-preset " + length),
              "line 8: program: has no field length; its fields are file, text, address, defines, machine, mem, mem1 and mem2."));
    const std::string bas = std::filesystem::absolute(kFixtures + "program.bas").generic_string();
    const std::string typed = programPreset(tmp.str(), "PC-1403H", "program:\n  file: " + bas + "\n  typed: true\n");
    CHECK(has(r.line("check-preset " + typed),
              "line 7: program: has no field typed; its fields are file, text, address, defines, machine, mem, mem1 and mem2."));
    const std::string words = programPreset(tmp.str(), "PC-1403H", "program:\n  text: |\n    Just some words.\n");
    CHECK(has(r.line("check-preset " + words), "line 7: program: text: is plain text, not a BASIC listing."));
}

namespace {

// 64 KB with the RAM [ramStart, ramEnd) and the BASIC pointers set.
class FakeMemory final : public c1403::ProgramMemory {
public:
    FakeMemory(std::uint16_t ramStart, std::uint16_t basic, std::uint16_t variables,
               const c1403::SystemRam& sys = c1403::kPc1403SystemRam, std::uint32_t ramEnd = 0x10000)
        : ramStart_(ramStart), ramEnd_(ramEnd), sys_(sys) {
        set16(sys.basicStart, basic);
        set16(sys.variables, variables);
    }
    std::uint16_t ramStart() const override { return ramStart_; }
    std::uint32_t ramEnd() const override { return ramEnd_; }
    const c1403::SystemRam& systemRam() const override { return sys_; }
    const c1403::BasicDialect& basic() const override { return c1403::kPc1403Basic; }
    std::uint8_t peek(std::uint16_t a) const override { return bytes_[a]; }
    Write write(std::uint16_t a, const std::uint8_t* data, std::size_t size) override {
        for (std::size_t i = 0; i < size; ++i) bytes_[(a + i) & 0xFFFF] = data[i];
        return {true, 0};
    }

private:
    void set16(std::uint16_t a, std::uint16_t v) {
        bytes_[a] = static_cast<std::uint8_t>(v);
        bytes_[a + 1] = static_cast<std::uint8_t>(v >> 8);
    }
    std::uint16_t ramStart_;
    std::uint32_t ramEnd_;
    const c1403::SystemRam& sys_;
    std::vector<std::uint8_t> bytes_ = std::vector<std::uint8_t>(0x10000, 0);
};

} // namespace

// What the loaded code's reply advises, by where the code lies.
TEST(loader_code_advice) {
    using c1403::program::codeAdvice;
    const FakeMemory h(0x8000, 0x8030, 0xF000);   // PC-1403H, BASIC at its default start
    const auto inBasic = codeAdvice(h, 0x8030, 0x8036);
    CHECK_EQ(inBasic.newCommand, std::string("POKE &FF01,&37,&80"));
    CHECK_EQ(inBasic.newNote, std::string("Type it in RUN mode, then NEW in PRO mode (it erases the BASIC program): "
                                          "BASIC then starts right after the code, at &8037."));
    CHECK_EQ(inBasic.callCommand, std::string("CALL &8030"));
    const auto system = codeAdvice(h, 0x8010, 0x8016);
    CHECK_EQ(system.newCommand, std::string());
    CHECK_EQ(system.newNote, std::string("The code lies in &8000-&802F, where the ROM keeps copies of its system "
                                         "variables; load it at &8030 or higher."));
    const FakeMemory moved(0xE000, 0xE830, 0xF000);   // PC-1403, BASIC moved up by 2 KB
    const auto below = codeAdvice(moved, 0xE030, 0xE036);
    CHECK_EQ(below.newCommand, std::string());
    CHECK_EQ(below.newNote, std::string("BASIC starts at &E830, after the code, so it does not reach it."));
    const auto top = codeAdvice(moved, 0xEFF0, 0xEFFF);
    CHECK_EQ(top.newCommand, std::string());
    CHECK_EQ(top.newNote, std::string("The code reaches the variables (from &F000), so no BASIC start keeps BASIC off it."));
    const FakeMemory unset(0x8000, 0x0000, 0x0000);   // MEMORY ALL CLEAR not answered
    const auto none = codeAdvice(unset, 0x8030, 0x8036);
    CHECK_EQ(none.newCommand, std::string());
    CHECK_EQ(none.newNote, std::string("The BASIC pointers frame no BASIC area yet, so there is no advice on keeping "
                                       "BASIC off the code."));
    CHECK_EQ(none.callCommand, std::string("CALL &8030"));
    // The PC-1401: BASIC from the RAM's start, its pointer at 46E1, the
    // variables from 45D0.
    const FakeMemory pc1401(0x3800, 0x3800, 0x45D0, c1403::kPc1401SystemRam, 0x4800);
    CHECK_EQ(codeAdvice(pc1401, 0x3800, 0x3806).newCommand, std::string("POKE &46E1,&07,&38"));
    CHECK_EQ(c1403::program::codeRefusal(pc1401, 0x47F0, 0x20),
             std::string("The code (&47F0-&480F) does not fit into the RAM (&3800-&47FF)."));
}

// The advice followed on the ROM: POKE in RUN mode, NEW in PRO mode move
// BASIC behind code loaded at its start, and a line typed then leaves the
// code as it was.
TEST(loader_code_advice_on_the_rom) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-loader");
    const std::string bin = std::filesystem::absolute(kFixtures + "store5a.bin").generic_string();
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("preset " + programPreset(tmp.str(), "PC-1403H", "program:\n  file: " + bin + "\n  address: 0x8030\n")),
             std::string("done\n"));
    const std::vector<std::uint8_t> code = readBytes(kFixtures + "store5a.bin");
    CHECK(peek(r, 0x8030, 7) == code);
    modeKey(r);   // RUN: one BASIC key after the boot's CAL
    CHECK(r.done("type POKE &FF01,&37,&80"));
    CHECK(r.done("wait"));
    modeKey(r);   // PRO
    CHECK(r.done("type NEW"));
    CHECK(r.done("wait"));
    CHECK_EQ(peek16(r, 0xFF01), 0x8037u);
    CHECK(r.done("type 10 END"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("list-basic"), std::string("done 1\n10 END\n"));
    CHECK(peek(r, 0x8030, 7) == code);
}

TEST(loader_pc1401_listings_store_what_the_rom_stores) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    for (const char* name : {"keywords", "abbrev", "quirks", "program", "chars", "pc1403-words"}) {
        Run r;
        if (!c1403::test::ready(r, "PC-1401")) return;
        CHECK_EQ(r.line("open " + kFixtures1401 + name + ".bas"),
                 "done 1\nfile-kind " + std::string(name) + ".bas basic-program\n");
        const std::vector<std::uint8_t> want = readBytes(kFixtures1401 + name + ".ram.bin");
        CHECK(!want.empty());
        if (programArea(r, 0x46E1) != want) {
            std::fprintf(stderr, "  %s: the program area differs from pc1401/%s.ram.bin\n", name, name);
            CHECK(false);
        }
        CHECK_EQ(peek16(r, 0x46E1), 0x3800u);
    }
}

// On the PC-1402 BASIC starts at 2000; a loaded tape image runs and LISTs,
// its password stored as PASS stores it (46C0 F5 and the characters, 46D9
// bit 5); a program without one clears the flag.
TEST(loader_pc1402_program_runs_with_its_password) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, "PC-1402")) return;
    CHECK(r.done("open " + kFixtures + "tap/TEST64-PASS.tap"));
    CHECK_EQ(peek16(r, 0x46E1), 0x2000u);
    CHECK(peek(r, 0x46C0, 8) == (std::vector<std::uint8_t>{0xF5, 'A', 'B', 0, 0, 0, 0, 0}));
    CHECK((peek(r, 0x46D9, 1).at(0) & 0x20) != 0);
    CHECK(c1403::test::mode(r, "RUN"));
    CHECK(r.done("type RUN"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect TEST OK"), std::string("done\n"));
    CHECK(r.done("key enter"));
    CHECK(r.done("wait"));
    CHECK(r.done("open " + kFixtures + "tap/TEST64.tap"));
    CHECK((peek(r, 0x46D9, 1).at(0) & 0x20) == 0);
    CHECK(c1403::test::mode(r, "PRO"));
    CHECK(r.done("type LIST"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect 10:REM AAAA"), std::string("done\n"));
}

// Code goes into the PC-1401's RAM (3800-47FF) and nowhere else; a tape
// image with the PC-1403's own tokens is refused.
TEST(loader_pc1401_code_and_refusals) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1401-loader");
    Run r;
    if (!c1403::test::ready(r, "PC-1401")) return;
    CHECK(has(r.line("open " + kFixtures + "store5a.tap"),
              "The code (&E030-&E036) does not fit into the RAM (&3800-&47FF)."));
    const std::string preset = tmp.str() + "/code.pc1401";
    const std::string bin = std::filesystem::absolute(kFixtures + "store5a.bin").generic_string();
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1401\nprogram:\n  file: " << bin << "\n  address: 0x3900\n";
    }
    CHECK(r.done("preset " + preset));
    CHECK(peek(r, 0x3900, 7) == readBytes(kFixtures + "store5a.bin"));
    std::string why;
    const std::vector<std::uint8_t> renum = c1403::program::tapeImage("10 RENUM\n", "R", &why, c1403::kPc1403Basic);
    CHECK(!renum.empty());
    writeBytes(tmp.str() + "/RENUM.tap", renum);
    const std::vector<std::uint8_t> before = peek(r, 0x3800, 0x40);
    CHECK(has(r.line("open " + tmp.str() + "/RENUM.tap"),
              "refused: RENUM.tap: The tape image holds a program for another machine than the PC-1401."));
    CHECK(peek(r, 0x3800, 0x40) == before);   // nothing written
}

// The PC-1421: a listing with a financial word in a string and a remark goes
// to 3800 and runs; machine code goes into its RAM.
TEST(loader_pc1421_listing_and_code) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1421-loader");
    Run r;
    if (!c1403::test::ready(r, "PC-1421")) return;
    writeText(tmp.str() + "/ok.bas", "10 REM NPV SI.\n20 A$=\"NPV\":PRINT A$;(1+2)*14\n");
    CHECK(r.done("open " + tmp.str() + "/ok.bas"));
    CHECK_EQ(peek16(r, 0x46E1), 0x3800u);
    CHECK(c1403::test::mode(r, "RUN"));
    CHECK(r.done("type RUN"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect NPV42"), std::string("done\n"));
    // LIDP &3A00, LIA &5A, STD, RTN at 3900; CALL &3900 stores 5A at 3A00.
    const std::vector<std::uint8_t> code{0x10, 0x3A, 0x00, 0x02, 0x5A, 0x52, 0x37};
    writeBytes(tmp.str() + "/store.bin", code);
    const std::string preset = tmp.str() + "/code.pc1421";
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1421\nprogram:\n  file: " << tmp.str() << "/store.bin\n  address: 0x3900\n"
          << "keys:\n  - key: basic\n  - type: CALL &3900\n  - let-it-finish:\n";
    }
    CHECK(r.done("preset " + preset));
    CHECK(peek(r, 0x3900, 7) == code);
    CHECK(peek(r, 0x3A00, 1) == std::vector<std::uint8_t>{0x5A});
}

// Load Program…'s file (`open` with `program`): a CSAVE M image named .bas
// goes to the machine-code flow, a listing and a .bin to theirs; a preset
// is refused, by its extension or its content.
TEST(loader_load_program_routes_by_content) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    namespace op = calcu::opening;
    namespace ss = calcu::sessions;
    auto chosen = [&](const std::string& name, std::vector<std::uint8_t> bytes) {
        op::OpenRequest q{{op::OpenedFile{name, std::nullopt, std::move(bytes)}}, op::Way::Dialog};
        q.program = true;
        return r.server->host().command(ss::Command{op::kOpenCommand, q.toValue()});
    };
    auto textBytes = [](const std::string& s) { return std::vector<std::uint8_t>(s.begin(), s.end()); };
    r.server->host().readTopic(op::kProgramOpenedTopic.value);   // what came before
    CHECK(chosen("code.bas", readBytes(kFixtures + "store5a.tap")).done);
    CHECK(chosen("six.bas", textBytes("10 PRINT 6*7\n")).done);
    CHECK(chosen("store5a.bin", readBytes(kFixtures + "store5a.bin")).done);
    const auto read = r.server->host().readTopic(op::kProgramOpenedTopic.value);
    CHECK(read && read->items.size() == 3);
    if (read && read->items.size() == 3) {
        const char* kinds[] = {"machine-code-program", "basic-program", "machine-code-program"};
        for (std::size_t i = 0; i < 3; ++i) {
            const auto* p = ss::payloadAs<op::ProgramOpenedPayload>(read->items[i]);
            CHECK(p && p->kind == kinds[i]);
        }
    }
    const auto preset = chosen("six.pc1403h", textBytes("format-version: 2\nmodel: PC-1403H\n"));
    CHECK(!preset.done);
    CHECK_EQ(preset.reason, std::string("six.pc1403h is a preset; use Load Preset… to load it."));
    const auto byContent = chosen("six.txt", textBytes("format-version: 2\nmodel: PC-1403H\n"));
    CHECK_EQ(byContent.reason, std::string("six.txt is a preset; use Load Preset… to load it."));
}

// An assembly source (`.machine pc1403`) assembles into the file with the
// CE-140F header, which then loads as that file does: by Load Program… as
// `program-opened` under the file's name,
// by the harness's `open` and `load-code` at once; its include is read
// beside it. One that does not assemble, or names no `.machine`, is refused
// with cuasm's diagnostics; one for other models, by its `.machine`.
TEST(loader_assembly_source_loads_as_its_file) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1403-asm");
    Run r;
    if (!c1403::test::ready(r, "PC-1403H")) return;
    namespace op = calcu::opening;
    namespace ss = calcu::sessions;
    const std::string source = ".cpu sc61860\n.machine pc1403, pc1403h\n.include \"defs.inc\"\n.org 0xE030\n"
                               "        lidp TARGET\n        lia 0x5A\n        std\n        rtn\n";
    writeText(tmp.str() + "/defs.inc", "TARGET = 0xE100\n");
    const std::string asmPath = tmp.str() + "/store5a.asm";
    writeText(asmPath, source);

    r.server->host().readTopic(op::kProgramOpenedTopic.value);   // what came before
    op::OpenRequest q{{op::OpenedFile{"store5a.asm", asmPath, std::vector<std::uint8_t>(source.begin(), source.end())}},
                      op::Way::Dialog};
    q.program = true;
    CHECK(r.server->host().command(ss::Command{op::kOpenCommand, q.toValue()}).done);
    const auto read = r.server->host().readTopic(op::kProgramOpenedTopic.value);
    CHECK(read && read->items.size() == 1);
    if (read && read->items.size() == 1) {
        const auto* p = ss::payloadAs<op::ProgramOpenedPayload>(read->items[0]);
        CHECK(p && p->name == "store5a.ce140f.bin" && p->kind == "machine-code-program");
        CHECK(p && p->bytes == diskFile(readBytes(kFixtures + "store5a.bin"), 0xE030, 0));
    }

    CHECK_EQ(r.line("open " + asmPath), std::string("done 1\nfile-kind store5a.asm assembly-source\n"));
    CHECK(peek(r, 0xE030, 7) == readBytes(kFixtures + "store5a.bin"));
    modeKey(r);   // RUN
    CHECK(r.done("type CALL &E030"));
    CHECK(r.done("wait"));
    CHECK(peek(r, 0xE100, 1) == std::vector<std::uint8_t>{0x5A});
    CHECK(has(r.line("load-code " + asmPath), "range: &E030"));

    writeText(tmp.str() + "/bad.asm", ".cpu sc61860\n.machine pc1403\n.org 0xE030\nfoo\n");
    const std::string bad = r.line("open " + tmp.str() + "/bad.asm");
    CHECK(has(bad, "refused: bad.asm does not assemble: "));
    CHECK(has(bad, "bad.asm:4:1: error: unknown instruction `foo` for cpu sc61860"));
    writeText(tmp.str() + "/plain.asm", ".cpu sc61860\n.org 0xE030\nrtn\n");
    CHECK(has(r.line("load-code " + tmp.str() + "/plain.asm"),
              "refused: plain.asm does not assemble: cuasm: error: -f load: the source has no `.machine`"));
    // A source for other models: refused by its `.machine`, by `open` and `load-code` alike.
    writeText(tmp.str() + "/other.asm", ".cpu sc61860\n.machine pc1401, pc1402\n.org 0x3830\nrtn\n");
    for (const char* how : {"open ", "load-code "})
        CHECK_EQ(r.line(how + tmp.str() + "/other.asm"),
                 std::string("refused: other.asm is for the PC-1401 and PC-1402; this is a PC-1403H.\n"));
}

// ── The PC-1360 ─────────────────────────────────────────────────────────
//
// Its program area on the RAM card: from the start pointer FFD7 to the end
// pointer FFD9, both FF markers included, as the ROM stored the lines of
// tests/fixtures/pc1360/ when they were typed (a 32 KB card in slot 1, BASIC
// from 8030); the ROM's own tapes (ID 72, 73) load as their program; code
// goes onto the card; a card of 8 KB moves the RAM to E000-FFFF; a program
// of the other machine's BASIC is refused.

namespace {

const std::string kFixtures1360 = "sc61860/tests/fixtures/pc1360/";

bool ready1360(Run& r) {
    return c1403::test::romsFor(c1403::kPc1360) && c1403::test::ready(r, c1403::kPc1360);
}

} // namespace

TEST(loader_pc1360_listings_store_what_the_rom_stores) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    for (const char* name : {"keywords", "quirks", "program", "chars"}) {
        Run r;
        if (!ready1360(r)) return;
        CHECK_EQ(r.line("open " + kFixtures1360 + name + ".bas"),
                 "done 1\nfile-kind " + std::string(name) + ".bas basic-program\n");
        if (programArea(r, 0xFFD7) != readBytes(kFixtures1360 + name + ".ram.bin")) {
            std::fprintf(stderr, "  %s: the program area differs from %s.ram.bin\n", name, name);
            CHECK(false);
        }
        CHECK_EQ(peek16(r, 0xFFD7), 0x8030u);
        CHECK_EQ(peek16(r, 0xFFDB), 0x8030u);   // MERGE: the start, as after typing
    }
}

// CSAVE "CAL" of the ROM: the program runs (A=3 gives 9) and LISTs; with
// "PW" the password is stored as PASS stores it, FFEA b5 set.
TEST(loader_pc1360_tape_images) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Run r;
    if (!ready1360(r)) return;
    CHECK_EQ(r.line("open " + kFixtures1360 + "csave.tap"), std::string("done 1\nfile-kind csave.tap basic-program\n"));
    const std::vector<std::uint8_t> none = peek(r, 0xFFEA, 1);
    CHECK(none.size() == 1 && (none[0] & 0x20) == 0);
    CHECK(r.done("type RUN"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect A="), std::string("done\n"));
    CHECK(r.done("type 3"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect 9."), std::string("done\n"));
    CHECK(r.done("key brk"));
    CHECK(r.done("wait"));
    CHECK(c1403::test::mode(r, "PRO"));
    CHECK(r.done("type LIST"));
    CHECK(r.done("wait"));
    CHECK_EQ(r.line("expect 10:REM CAL"), std::string("done\n"));

    Run p;
    if (!ready1360(p)) return;
    CHECK(p.done("open " + kFixtures1360 + "csave-password.tap"));
    const std::vector<std::uint8_t> flag = peek(p, 0xFFEA, 1);
    CHECK(flag.size() == 1 && (flag[0] & 0x20) == 0x20);
    CHECK(peek(p, 0xFFDF, 8) == (std::vector<std::uint8_t>{0xF5, 'P', 'W', 0, 0, 0, 0, 0}));
}

// CSAVE M code (the PC-1403's store5a.tap, ID 76: the same on the PC-1360)
// goes to E030 on the card and runs; below the card it is refused, with the
// card's range; a card of 8 KB alone moves the RAM to E000-FFFF.
TEST(loader_pc1360_machine_code_on_the_card) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Run r;
    if (!ready1360(r)) return;
    CHECK(r.done("open " + kFixtures + "store5a.tap"));
    CHECK(peek(r, 0xE030, 7) == readBytes(kFixtures + "store5a.bin"));
    CHECK(r.done("type CALL &E030"));
    CHECK(r.done("wait"));
    CHECK(peek(r, 0xE100, 1) == std::vector<std::uint8_t>{0x5A});
    const std::string bin = kFixtures + "store5a.bin";
    CHECK(has(r.line("load-code " + bin + " address=7FFE"),
              "The code (&7FFE-&8004) does not fit into the RAM (&8000-&FFFF)."));
    CHECK_EQ(r.line("attach slot-1 RAM-8K"), std::string("done\n"));
    CHECK(r.done("wait"));
    CHECK(r.done("key y"));
    CHECK(r.done("wait"));
    CHECK_EQ(peek16(r, 0xFFD7), 0xE030u);
    CHECK(has(r.line("load-code " + bin + " address=8100"),
              "The code (&8100-&8106) does not fit into the RAM (&E000-&FFFF)."));
    CHECK(has(r.line("load-code " + bin + " address=E800"), "range: "));
    // A source of `.machine pc1360` assembles into the same tape and loads.
    calcu::testing::TempFolder tmp("c1360-asm");
    writeText(tmp.str() + "/store.asm", ".cpu sc61860\n.machine pc1360\n.org 0xE030\n"
                                        "        lidp 0xE100\n        lia 0x5A\n        std\n        rtn\n");
    CHECK_EQ(r.line("open " + tmp.str() + "/store.asm"), std::string("done 1\nfile-kind store.asm assembly-source\n"));
    CHECK(peek(r, 0xE030, 7) == readBytes(bin));
    writeText(tmp.str() + "/other.asm", ".cpu sc61860\n.machine pc1403\n.org 0xE030\nrtn\n");
    CHECK_EQ(r.line("open " + tmp.str() + "/other.asm"),
             std::string("refused: other.asm is for the PC-1403; this is a PC-1360.\n"));
}

// A program saved with c1403 save-basic (a PC-1360 tape image and a
// listing) loads back to the same program area.
TEST(loader_pc1360_save_basic_round_trip) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    calcu::testing::TempFolder tmp("c1360-loader");
    Run r;
    if (!ready1360(r)) return;
    CHECK(r.done("open " + kFixtures1360 + "program.bas"));
    const std::vector<std::uint8_t> want = readBytes(kFixtures1360 + "program.ram.bin");
    CHECK(programArea(r, 0xFFD7) == want);
    CHECK(r.done("c1403 save-basic " + tmp.str() + "/SAVED.tap"));
    CHECK(r.done("c1403 save-basic " + tmp.str() + "/saved.bas"));
    const std::vector<std::uint8_t> tap = readBytes(tmp.str() + "/SAVED.tap");
    CHECK(!tap.empty() && tap[0] == 0x72);   // the PC-1360's CSAVE
    for (const char* file : {"/SAVED.tap", "/saved.bas"}) {
        Run back;
        if (!ready1360(back)) return;
        CHECK(back.done("open " + tmp.str() + file));
        CHECK(programArea(back, 0xFFD7) == want);
    }
}

// A BASIC tape image names its computer: a PC-1403 one is refused on the
// PC-1360, a PC-1360 one on the PC-1403H and the PC-1401.
TEST(loader_pc1360_tapes_of_the_other_machine) {
    using c1403::program::Wanted;
    const std::vector<std::uint8_t> pc1403 = readBytes(kFixtures + "tap/TEST64.tap");
    const std::vector<std::uint8_t> pc1360 = readBytes(kFixtures1360 + "csave.tap");
    CHECK_EQ(c1403::program::read(pc1403, Wanted::Basic, c1403::kPc1360Basic).refusal,
             std::string("The tape image holds a PC-1403 program, not one for the PC-1360."));
    CHECK_EQ(c1403::program::read(pc1360, Wanted::Basic, c1403::kPc1403Basic).refusal,
             std::string("The tape image holds a PC-1360 program, not one for the PC-1403."));
    CHECK_EQ(c1403::program::read(pc1360, Wanted::Basic, c1403::kPc1401Basic).refusal,
             std::string("The tape image holds a PC-1360 program, not one for the PC-1401."));
    const c1403::program::ProgramFile f = c1403::program::read(pc1360, Wanted::Basic, c1403::kPc1360Basic);
    CHECK(f.refusal.empty());
    CHECK(f.kind == c1403::program::Kind::TapeBasic);
    CHECK_EQ(f.name, std::string("CAL"));
}

// A preset's program on the PC-1360, its card a fresh one by the name its
// picker shows: 32 KB, by POWER off and on too; 8 KB, from E030.
TEST(loader_pc1360_preset_program) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    calcu::testing::TempFolder tmp("c1360-loader");
    const std::string tap = std::filesystem::absolute(kFixtures1360 + "csave.tap").generic_string();
    const std::string preset = tmp.str() + "/prog.pc1360";
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1360\nslot-1: { name: RAM card 32 KB }\nkeys:\n  - key: y\n  - switch: power off\n  - switch: power on\n"
          << "program:\n  file: " << tap << "\nkeys:\n  - type: RUN\n  - type: 3\n  - expect: 9.\n";
    }
    {
        Run r;
        CHECK(r.server != nullptr);
        if (!r.server) return;
        CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
        CHECK_EQ(peek16(r, 0xFFD7), 0x8030u);
    }
    {
        std::ofstream p(preset);
        p << "format-version: 2\nmodel: PC-1360\nslot-1: { name: RAM card 8 KB }\nkeys:\n  - key: y\n"
          << "program:\n  file: " << tap << "\n";
    }
    Run r;
    CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
    CHECK(has(r.line("capabilities"), "place slot-1 RAM-8K\n"));
    CHECK_EQ(peek16(r, 0xFFD7), 0xE030u);
    CHECK(programArea(r, 0xFFD7).size() > 2);
}

// ── The PC-1421, the PC-1261, the PC-1460 and the PC-1350 ──

namespace {

struct Keyword {
    std::string name;
    std::vector<std::uint8_t> token;
};

// A keyword table of a ROM: the name's length in b0-b3 of its first byte,
// the name, the token, the handler; a byte with b0-b3 clear ends it. `prefix`
// goes before each token in a program.
void addKeywords(std::vector<Keyword>& out, const std::vector<std::uint8_t>& rom, std::size_t at,
                 std::vector<std::uint8_t> prefix = {}) {
    while (at < rom.size() && (rom[at] & 0x0F)) {
        const std::size_t n = rom[at] & 0x0F;
        if (at + n + 4 > rom.size()) return;
        Keyword k{std::string(rom.begin() + static_cast<std::ptrdiff_t>(at + 1), rom.begin() + static_cast<std::ptrdiff_t>(at + 1 + n)), prefix};
        k.token.push_back(rom[at + 1 + n]);
        out.push_back(std::move(k));
        at += n + 4;
    }
}

struct OwnBasic {
    const char* model;
    const char* fixtures;   // the folder under tests/fixtures/, or none
    unsigned startPointer;
    unsigned codeAt;   // free RAM for a routine
};
constexpr OwnBasic kPc1421Own{c1403::kPc1421, "pc1421", 0x46E1, 0x3900};
constexpr OwnBasic kPc1261Own{c1403::kPc1261, "pc1261", 0x66E1, 0x5000};
constexpr OwnBasic kPc1460Own{c1403::kPc1460, "pc1460", 0xFF01, 0xC000};
constexpr OwnBasic kPc1350Own{c1403::kPc1350, nullptr, 0x6F01, 0x6800};

} // namespace

// What the BASIC work rests on: each keyword of the ROM's own tables
// (PC-1261 A43B; PC-1460 bank 00 at 44AE, and 48BF with the prefix EF;
// PC-1350 A638), typed into a line, is stored as its token. The same lines
// as a listing give the same bytes.
TEST(loader_rom_stores_every_keyword_as_its_token) {
    for (const OwnBasic& m : {kPc1261Own, kPc1460Own, kPc1350Own}) {
        SKIP_UNLESS(c1403::test::romsFor(m.model), c1403::test::kNoRoms);
        std::vector<Keyword> keywords;
        if (std::string(m.model) == c1403::kPc1261) {
            addKeywords(keywords, readBytes("roms/PC1261-BASIC.bin"), 0xA43B - 0x8000);
            CHECK_EQ(keywords.size(), std::size_t{80});
        } else if (std::string(m.model) == c1403::kPc1350) {
            addKeywords(keywords, readBytes("roms/PC1350-BASIC.bin"), 0xA638 - 0x8000);
            CHECK_EQ(keywords.size(), std::size_t{92});
        } else {
            const std::vector<std::uint8_t> bank = readBytes("roms/PC1460-BANK00.bin");
            addKeywords(keywords, bank, 0x44AE - 0x4000);
            addKeywords(keywords, bank, 0x48BF - 0x4000, {0xEF});
            CHECK_EQ(keywords.size(), std::size_t{131});
        }
        Run r;
        if (!c1403::test::ready(r, m.model)) return;
        CHECK(c1403::test::mode(r, "PRO"));
        std::vector<std::uint8_t> want{0xFF};
        for (std::size_t i = 0; i < keywords.size(); ++i) {
            const Keyword& k = keywords[i];
            CHECK(r.done("type " + std::to_string(i + 1) + " " + k.name));
            CHECK(r.done("wait 0.4s"));
            want.insert(want.end(), {0x00, static_cast<std::uint8_t>(i + 1), static_cast<std::uint8_t>(k.token.size() + 1)});
            want.insert(want.end(), k.token.begin(), k.token.end());
            want.push_back(0x0D);
        }
        want.push_back(0xFF);
        const std::vector<std::uint8_t> stored = programArea(r, m.startPointer);
        if (stored != want) {
            const auto [a, b] = std::mismatch(stored.begin(), stored.end(), want.begin(), want.end());
            std::fprintf(stderr, "  %s: differs from byte %td\n", m.model, a - stored.begin());
            CHECK(false);
        }
        calcu::testing::TempFolder tmp("c1403-keywords");
        std::string listing;
        for (std::size_t i = 0; i < keywords.size(); ++i) listing += std::to_string(i + 1) + " " + keywords[i].name + "\n";
        writeText(tmp.str() + "/all.bas", listing);
        CHECK_EQ(r.line("open " + tmp.str() + "/all.bas"), std::string("done 1\nfile-kind all.bas basic-program\n"));
        CHECK(programArea(r, m.startPointer) == want);
    }
}

// Every character of the keyboard reaches a string as the ROM's code for it.
TEST(loader_rom_stores_the_typed_characters) {
    for (const OwnBasic& m : {kPc1261Own, kPc1460Own, kPc1350Own}) {
        SKIP_UNLESS(c1403::test::romsFor(m.model), c1403::test::kNoRoms);
        Run r;
        if (!c1403::test::ready(r, m.model)) return;
        CHECK(c1403::test::mode(r, "PRO"));
        c1403::test::typeLines(r, {"10 PRINT \"(,;:)?@#$%&!<>^√π\"", "20 A=B*C/2+1-D"});
        const std::string chars = "\"(,;:)?@#$%&!<>^\xFC\xFB\"";
        std::vector<std::uint8_t> want{0xFF, 0x00, 0x0A, static_cast<std::uint8_t>(chars.size() + 2), 0xDE};
        want.insert(want.end(), chars.begin(), chars.end());
        const std::string sum = "A=B*C/2+1-D";
        want.insert(want.end(), {0x0D, 0x00, 0x14, static_cast<std::uint8_t>(sum.size() + 1)});
        want.insert(want.end(), sum.begin(), sum.end());
        want.insert(want.end(), {0x0D, 0xFF});
        CHECK(programArea(r, m.startPointer) == want);
    }
}

// The listings of the fixtures load as the ROM stored them when they were
// typed; saved as a tape image and as a listing they load back the same.
TEST(loader_own_listings_store_what_the_rom_stores) {
    for (const OwnBasic& m : {kPc1421Own, kPc1261Own, kPc1460Own}) {
        SKIP_UNLESS(c1403::test::romsFor(m.model), c1403::test::kNoRoms);
        calcu::testing::TempFolder tmp("c1403-own-basic");
        const std::string folder = "sc61860/tests/fixtures/" + std::string(m.fixtures) + "/";
        std::vector<std::string> names{"keywords", "abbrev", "quirks", "program"};
        if (std::string(m.model) == c1403::kPc1421) names.insert(names.end(), {"chars", "financial"});
        writeText(tmp.str() + "/other.bas", "1 END\n");   // loaded in between, so that each load is seen
        Run r;
        if (!c1403::test::ready(r, m.model)) return;
        const auto same = [&](const std::string& file, const std::vector<std::uint8_t>& want) {
            CHECK(r.done("open " + tmp.str() + "/other.bas"));
            CHECK(r.done("open " + file));
            if (programArea(r, m.startPointer) == want) return;
            std::fprintf(stderr, "  %s: the program area after %s differs\n", m.model, file.c_str());
            CHECK(false);
        };
        for (const std::string& name : names) {
            const std::vector<std::uint8_t> want = readBytes(folder + name + ".ram.bin");
            CHECK(want.size() > 2);
            same(folder + name + ".bas", want);
            CHECK(r.done("c1403 save-basic " + tmp.str() + "/S.tap"));
            CHECK(r.done("c1403 save-basic " + tmp.str() + "/s2.bas"));
            same(tmp.str() + "/S.tap", want);
            same(tmp.str() + "/s2.bas", want);
        }
    }
}

// Lines the ROM tokenized load into a fresh machine and run; machine code
// loads and runs, from a file and from an assembly source for the model.
TEST(loader_own_lines_and_code) {
    for (const OwnBasic& m : {kPc1261Own, kPc1460Own}) {
        SKIP_UNLESS(c1403::test::romsFor(m.model), c1403::test::kNoRoms);
        calcu::testing::TempFolder tmp("c1403-own-code");
        std::vector<std::uint8_t> area;
        {
            Run r;
            if (!c1403::test::ready(r, m.model)) return;
            CHECK(c1403::test::mode(r, "PRO"));
            c1403::test::typeLines(r, {"10 A=6", "20 PRINT A*7"});
            area = programArea(r, m.startPointer);
        }
        CHECK(area.size() > 2);
        if (area.size() <= 2) return;
        writeBytes(tmp.str() + "/lines.img", {area.begin() + 1, area.end() - 1});
        Run r;
        if (!c1403::test::ready(r, m.model)) return;
        CHECK_EQ(r.line("open " + tmp.str() + "/lines.img"), std::string("done 1\nfile-kind lines.img basic-program\n"));
        CHECK(programArea(r, m.startPointer) == area);
        CHECK(c1403::test::mode(r, "RUN"));
        CHECK(r.done("type RUN"));
        CHECK(r.done("wait"));
        CHECK_EQ(r.line("expect 42"), std::string("done\n"));
        const auto hi = static_cast<std::uint8_t>(m.codeAt >> 8);
        const std::vector<std::uint8_t> code{0x10, static_cast<std::uint8_t>(hi + 1), 0x00, 0x02, 0x5A, 0x52, 0x37};
        writeBytes(tmp.str() + "/store.bin", code);
        char preset[200], call[32];
        std::snprintf(preset, sizeof preset, "type CALL &%04X", m.codeAt);
        std::snprintf(call, sizeof call, "0x%04X", m.codeAt);
        const std::string file = tmp.str() + "/code.pc" + std::string(m.model).substr(3);
        {
            std::ofstream p(file, std::ios::binary);
            p << "format-version: 2\nmodel: " << m.model << "\n";
            if (std::string(m.model) == c1403::kPc1460) p << "slot-1: { name: RAM card 32 KB }\nkeys:\n  - key: y\n";
            p << "program:\n  file: " << tmp.str() << "/store.bin\n  address: " << call << "\n";
        }
        const std::string loaded = r.line("preset " + file);
        CHECK_EQ(loaded, std::string("done\n"));
        CHECK(peek(r, m.codeAt, 7) == code);
        CHECK(c1403::test::mode(r, "RUN"));
        CHECK(r.done(preset));
        CHECK(r.done("wait"));
        CHECK(peek(r, m.codeAt + 0x100, 1) == std::vector<std::uint8_t>{0x5A});
        writeText(tmp.str() + "/own.asm", ".cpu sc61860\n.machine pc" + std::string(m.model).substr(3) + "\n.org " + call +
                                              "\n        lia 0x3C\n        rtn\n");
        CHECK(r.done("open " + tmp.str() + "/own.asm"));
        CHECK(peek(r, m.codeAt, 3) == (std::vector<std::uint8_t>{0x02, 0x3C, 0x37}));
    }
}

// ── The PC-1350 ──

// A listing in a preset, with a card and without one: it goes to the start
// of the RAM, runs and comes back as it was; graphics reach the glass.
TEST(loader_pc1350_preset_with_and_without_a_card) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1350), c1403::test::noRoms(c1403::kPc1350));
    calcu::testing::TempFolder tmp("c1350-preset");
    const std::string listing = "10 CLS:WAIT 0\n20 A$=\"π√@^<>\":PRINT A$\n30 LINE (0,31)-(149,31)\n40 GOTO 40\n";
    struct Case {
        const char* slot;
        unsigned start;
    };
    for (const Case& c : {Case{"", 0x6030}, Case{"slot-1: { name: RAM card 8 KB }\n", 0x4030},
                          Case{"slot-1: { name: RAM card 16 KB }\n", 0x2030}}) {
        const std::string file = tmp.str() + "/a.pc1350";
        std::string text = "format-version: 2\nmodel: PC-1350\n" + std::string(c.slot) + "program:\n  text: |\n";
        std::istringstream lines(listing);
        for (std::string l; std::getline(lines, l);) text += "    " + l + "\n";
        writeText(file, text);
        Run r;
        CHECK_EQ(r.line("preset " + file), std::string("done\n"));
        CHECK_EQ(peek16(r, 0x6F01), c.start);
        CHECK_EQ(r.line("list-basic"), "done 4\n" + listing);
        CHECK(r.done("type RUN"));
        CHECK(r.done("wait 2s"));
        CHECK_EQ(r.line("expect π√@^<>"), std::string("done\n"));
        const auto out = r.machine()->readDisplay();
        const auto& f = std::get<calcu::machine::DotMatrixFrame>(out.frame);
        int lit = 0;
        for (int x = 0; x < f.width; ++x) lit += f.dots[static_cast<std::size_t>(31 * f.width + x)];
        CHECK_EQ(lit, 150);
    }
}

// Machine code goes into the machine's own RAM and onto its card, runs by
// CALL, and is refused below them with the range.
TEST(loader_pc1350_machine_code) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1350), c1403::test::noRoms(c1403::kPc1350));
    calcu::testing::TempFolder tmp("c1350-code");
    const std::vector<std::uint8_t> code{0x10, 0x69, 0x80, 0x02, 0x5A, 0x52, 0x37};
    const std::string file = tmp.str() + "/store.bin";
    writeBytes(file, code);
    Run r;
    CHECK(r.done("model PC-1350"));
    CHECK(r.done("wait"));
    CHECK(r.done("load-code " + file + " address=6900"));
    CHECK(peek(r, 0x6900, 7) == code);
    CHECK(r.done("type CALL &6900"));
    CHECK(r.done("wait"));
    CHECK(peek(r, 0x6980, 1) == std::vector<std::uint8_t>{0x5A});
    CHECK(r.line("load-code " + file + " address=4000").starts_with("refused"));
    CHECK(r.done("attach slot-1 RAM-8K"));
    CHECK(r.done("wait"));
    CHECK(r.done("load-code " + file + " address=4000"));
    CHECK(r.line("load-code " + file + " address=2000").starts_with("refused"));
    CHECK(r.line("load-code " + file + " address=6FFE").starts_with("refused"));
}
