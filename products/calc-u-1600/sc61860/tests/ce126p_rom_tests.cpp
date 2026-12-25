// The CE-126P with the PC-1403H's own ROM: LPRINT and LLIST (bank 09) talk
// to the emulated printer on the 11-pin port, the lines land on the
// library's paper, read back through the harness's `paper text`. Typed at
// the prompt as a user would. Skipped without roms/.

#include <cstdio>
#include <fstream>
#include <string>

#include "HarnessRun1403.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "testing/Files.hpp"
#include "testing/TempFolder.hpp"

namespace {

using c1403::test::command;
using c1403::test::has;
using c1403::test::mode;
using c1403::test::Run;

// Cold booted, MEMORY ALL CLEAR answered, the CE-126P plugged in (with
// `printer`), in RUN mode.
bool ready(Run& r, bool printer = true) {
    if (!c1403::test::ready(r, c1403::kPc1403H)) return false;
    if (printer) CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    return mode(r, "RUN");
}

} // namespace

// LPRINT of a string and of a number: the PC-1403's O and 0 reach the
// printer as its own codes (30 and the slashed F0), the text layer shows
// the characters.
TEST(ce126p_rom_lprint) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!ready(r)) return;
    CHECK(!has(command(r, "LPRINT \"HELLO\""), "ERROR"));
    CHECK(!has(command(r, "LPRINT 10"), "ERROR"));
    const std::string text = r.line("paper text");
    CHECK(has(text, "HELLO\n"));
    CHECK(has(text, "10"));
    CHECK(!has(text, "\xC3\x98"));   // no Ø: the ROM sends 30 for O
}

// LLIST prints the program's lines.
TEST(ce126p_rom_llist) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!ready(r)) return;
    mode(r, "PRO");
    command(r, "10 A=1");
    command(r, "20 PRINT A");
    mode(r, "RUN");
    CHECK(!has(command(r, "LLIST"), "ERROR"));
    const std::string text = r.line("paper text");
    CHECK(has(text, "10"));
    CHECK(has(text, "A=1"));
    CHECK(has(text, "PRINT A"));
}

// Without a printer LPRINT shows no error (the ROM's printer test finds
// none) and no paper comes out; FEED on the plugged-in printer feeds.
TEST(ce126p_rom_without_printer_and_feed) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!ready(r, false)) return;
    CHECK(!has(command(r, "LPRINT \"X\""), "ERROR"));
    CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    CHECK(!has(r.line("paper text"), "X"));
    CHECK(r.done("set-control CE-126P FEED on"));
    CHECK(r.done("set-control CE-126P FEED off"));
    CHECK(r.line("paper text").starts_with("done 1\n"));   // one empty line
}

// The printer and the CE-140F together on the port: a SAVE to X:, then an
// LPRINT.
TEST(ce126p_rom_beside_the_ce140f) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!ready(r)) return;
    CHECK_EQ(r.line("attach disk-drive CE-140F"), std::string("done\n"));
    CHECK_EQ(r.line("floppy { name: Formatted }"), std::string("done\n"));
    mode(r, "PRO");
    command(r, "10 A=1");
    mode(r, "RUN");
    CHECK(!has(command(r, "SAVE \"X:A\""), "ERROR"));
    CHECK(!has(command(r, "LPRINT \"DISK\""), "ERROR"));
    CHECK(has(r.line("paper text"), "DISK"));
    CHECK(has(command(r, "DSKF(1)"), "61952"));
}

// A preset plugs the printer in with `printer: CE-126P`, beside the drive of
// `disk-drive: CE-140F`; its keys LPRINT.
TEST(ce126p_rom_preset) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder t("calcu1403-ce126p");
    t.write("print.pc1403h", "format-version: 2\nmodel: PC-1403H\nprinter: CE-126P\ndisk-drive: CE-140F\nkeys:\n"
                             "  - key: enter\n  - wait: 1s\n  - key: basic\n  - wait: 1s\n"
                             "  - type: LPRINT 4711\n  - wait: 3s\n");
    Run r;
    if (!c1403::test::started(r, "PC-1403H")) return;
    CHECK_EQ(r.line("preset " + (t / "print.pc1403h")), std::string("done\n"));
    CHECK(has(r.line("paper text"), "4711"));
    CHECK(has(r.line("state control-state"), "\"id\":\"CE-140F\",\"name\":\"CE-140F\",\"plugged\":true"));
}

// The bundled examples print what they are made for, each to its end at
// full speed: the character table (its machine code sends each line
// unconverted: the katakana, 年, the slashed zero F0 at the end of row 0);
// the calendar of the year of the host's clock (the harness's: 2000, a leap
// year, 1 January a Saturday), then by RUN the one of a year typed (1
// January 2027 is a Friday); the PC-1401's two; each on both models of its family;
// the PC-1360's calendar.
TEST(ce126p_rom_bundled_examples_print) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    for (const char* model : {"PC-1403H", "PC-1403"}) {
        Run r;
        if (!c1403::test::started(r, model)) return;
        CHECK_EQ(r.line("preset examples:pc1403/printer/ce126p-charset.pc1403"), std::string("done\n"));
        const std::string paper = r.line("paper text");
        CHECK(has(paper, "  0123456789ABCDEF"));
        CHECK(has(paper, "0  + O@P`p⁰+ ｰﾀﾐÄ0"));
        CHECK(has(paper, "1 ≠−!1AQaq¹−｡ｱﾁﾑË年"));
        CHECK(has(paper, "F  Ø/?Ø_o▒㏘‾ｯｿﾏﾟß£"));
    }
    for (const char* model : {"PC-1403H", "PC-1403"}) {
        Run r;
        if (!c1403::test::started(r, model)) return;
        CHECK_EQ(r.line("preset examples:pc1403/printer/calendar.pc1403"), std::string("done\n"));
        std::string paper = r.line("paper text");
        CHECK(has(paper, "Calendar 2000"));
        CHECK(has(paper, "February 2000\nMo     7 14 21 28\nTu  1  8 15 22 29\n"));
        CHECK(has(paper, "December 2000"));
        r.line("type RUN");
        r.line("wait 1s");
        CHECK_EQ(r.line("expect Year calendar"), std::string("done\n"));
        r.line("key enter");
        r.line("wait 1s");
        CHECK_EQ(r.line("expect Year=?"), std::string("done\n"));
        r.line("type 2027");
        CHECK(r.line("wait-finished").starts_with("done"));
        paper = r.line("paper text");
        CHECK(has(paper, "Calendar 2027"));
        CHECK(has(paper, "Fr  1  8 15 22 29"));
        CHECK(has(paper, "December 2027"));
    }
    // The PC-1401's: the same table through its own routine (A85A, A7FA);
    // the calendar in upper case, its program loaded once the cold start
    // has set the BASIC pointers.
    for (const char* model : {"PC-1401", "PC-1402"}) {
        Run r;
        if (!c1403::test::started(r, model)) return;
        CHECK_EQ(r.line("preset examples:pc1401/printer/ce126p-charset.pc1401"), std::string("done\n"));
        const std::string paper = r.line("paper text");
        CHECK(has(paper, "0  + O@P`p⁰+ ｰﾀﾐÄ0"));
        CHECK(has(paper, "F  Ø/?Ø_o▒㏘‾ｯｿﾏﾟß£"));
    }
    for (const char* model : {"PC-1401", "PC-1402"}) {
        Run r;
        if (!c1403::test::started(r, model)) return;
        CHECK_EQ(r.line("preset examples:pc1401/printer/calendar.pc1401"), std::string("done\n"));
        const std::string paper = r.line("paper text");
        CHECK(has(paper, "FEBRUARY 2000\nMO     7 14 21 28\nTU  1  8 15 22 29\n"));
        CHECK(has(paper, "DECEMBER 2000"));
    }
    // The PC-1360's: the days of a week across.
    {
        Run r;
        if (!c1403::test::started(r, "PC-1360")) return;
        CHECK_EQ(r.line("preset examples:pc1360/printer/calendar.pc1360"), std::string("done\n"));
        const std::string paper = r.line("paper text");
        CHECK(has(paper, "    Calendar 2000\n"));
        CHECK(has(paper, "    February 2000\n Mo Tu We Th Fr Sa Su\n     1  2  3  4  5  6\n"));
        CHECK(has(paper, " 21 22 23 24 25 26 27\n 28 29\n"));
        CHECK(has(paper, "    December 2000\n"));
    }
}

// The calendars of the other models, each on every model of its family: the
// year of the harness's clock, to the last line of December.
TEST(ce126p_rom_calendars_of_the_other_models) {
    struct Case {
        const char* model;
        const char* preset;
        const char* february;
        const char* end;
    };
    const char* const acrossFeb = "    February 2000\n Mo Tu We Th Fr Sa Su\n     1  2  3  4  5  6\n";
    const char* const acrossEnd = " 18 19 20 21 22 23 24\n 25 26 27 28 29 30 31\n";
    const Case cases[] = {
        {"PC-1350", "pc1350/printer/calendar.pc1350", acrossFeb, acrossEnd},
        {"PC-1350J", "pc1350/printer/calendar.pc1350", acrossFeb, acrossEnd},
        {"PC-1261", "pc1261/printer/calendar.pc1261", acrossFeb, acrossEnd},
        {"PC-1460", "pc1460/printer/calendar.pc1460", "February 2000\nMo     7 14 21 28\nTu  1  8 15 22 29\n",
         "Sa  2  9 16 23 30\nSu  3 10 17 24 31\n"},
        {"PC-1421", "pc1421/printer/calendar.pc1421", "FEBRUARY 2000\nMO     7 14 21 28\nTU  1  8 15 22 29\n",
         "SA  2  9 16 23 30\nSU  3 10 17 24 31\n"},
    };
    for (const Case& c : cases) {
        if (!c1403::test::romsFor(c.model)) continue;
        Run r;
        if (!c1403::test::started(r, c.model)) return;
        CHECK_EQ(r.line(std::string("preset examples:") + c.preset), std::string("done\n"));
        const std::string paper = r.line("paper text");
        CHECK(has(paper, c.february));
        CHECK(has(paper, c.end));
    }
}

// The PC-1401 selects the printer with XOUT alone (bas-1401.rom@A875):
// LPRINT in a program prints, O and 0 as the printer's own codes; LLIST
// prints the program. Without a printer the program runs, nothing printed.
// PRINT and LPRINT are no direct commands on the PC-1401 (ERROR 1).
TEST(ce126p_rom_pc1401) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    for (bool printer : {true, false}) {
        Run r;
        if (!c1403::test::ready(r, c1403::kPc1401)) return;
        if (printer) CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
        mode(r, "PRO");
        c1403::test::typeLines(r, {"10 LPRINT \"HELLO\":LPRINT 10", "20 PRINT 7"});
        mode(r, "RUN");
        CHECK(has(command(r, "RUN"), "7."));
        r.line("wait 3s");
        const std::string text = r.line("paper text");
        if (!printer) {
            CHECK(text.starts_with("refused"));
            continue;
        }
        CHECK(has(text, "HELLO\n"));
        CHECK(has(text, "10."));
        CHECK(has(command(r, "LPRINT 10"), "ERROR 1"));
        CHECK(!has(command(r, "LLIST"), "ERROR"));
        r.line("wait 4s");
        const std::string listed = r.line("paper text");
        CHECK(has(listed, "10:LPRINT \"HELLO\":"));
        CHECK(has(listed, "20:PRINT 7"));
    }
}

// The PC-1360 selects the printer as the PC-1403 does
// (B4-1360.rom@46B7): LPRINT typed directly and in a program, LLIST.
TEST(ce126p_rom_pc1360) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::kNoPc1360Roms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1360)) return;
    CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    CHECK(!has(command(r, "LPRINT \"HELLO\""), "ERROR"));
    mode(r, "PRO");
    c1403::test::typeLines(r, {"10 LPRINT 10"});
    mode(r, "RUN");
    CHECK(!has(command(r, "RUN"), "ERROR"));
    CHECK(!has(command(r, "LLIST"), "ERROR"));
    r.line("wait 3s");
    const std::string text = r.line("paper text");
    CHECK(has(text, "HELLO\n"));
    CHECK(has(text, "10."));
    CHECK(has(text, "10:LPRINT 10"));
}

// A ROM dumper on the PC-1421, run from a preset as a test
// of a real one would: BASIC PEEKs its BASIC ROM from 8000 and LPRINTs it
// in hex on the CE-126P, 8 bytes a line (in arrays: a fixed string variable
// holds 7 characters); the paper holds the ROM file's bytes.
TEST(ce126p_rom_pc1421_dumper) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::testing::TempFolder tmp("c1421-dumper");
    const std::string preset = tmp.str() + "/dump.pc1421";
    std::ofstream(preset) << R"(format-version: 2
model: PC-1421
printer: CE-126P
program:
  text: |
    10 DIM H$(0)*16,B$(0)*16:H$(0)="0123456789ABCDEF"
    20 FOR A=&8000 TO &801F STEP 8:B$(0)=""
    30 FOR I=0 TO 7:C=PEEK (A+I):B$(0)=B$(0)+MID$ (H$(0),INT (C/16)+1,1)
    35 B$(0)=B$(0)+MID$ (H$(0),C-16*INT (C/16)+1,1):NEXT I
    40 LPRINT B$(0):NEXT A
keys:
  - key: basic
  - type: RUN
  - let-it-finish:
)";
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
    const std::string text = r.line("paper text");
    const std::vector<std::uint8_t> rom = calcu::testing::readBytes("roms/PC1421-BASIC.bin");
    CHECK(rom.size() == 0x8000);
    if (rom.size() != 0x8000) return;
    for (std::size_t line = 0; line < 4; ++line) {
        std::string hex;
        for (std::size_t i = 0; i < 8; ++i) {
            char two[3];
            std::snprintf(two, sizeof two, "%02X", rom[line * 8 + i]);
            hex += two;
        }
        CHECK(has(text, hex + "\n"));
    }
}

// The PC-1261 finds the CE-126P with its lines SEL1 and SEL2
// ([ROM:pc1261/bas-1261.rom@CBDC]): LPRINT and LLIST print, 0 and O as the
// printer's own codes; without a printer the program goes on, nothing
// printed. The PC-1460 and the PC-1350 select as the PC-1403.
TEST(ce126p_rom_pc1261_pc1460_pc1350) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1261), c1403::test::kNoPc1261Roms);
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1460), c1403::test::kNoPc1460Roms);
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1350), c1403::test::kNoPc1350Roms);
    for (const char* model : {c1403::kPc1261, c1403::kPc1460, c1403::kPc1350})
        for (const bool printer : {true, false}) {
            Run r;
            if (!c1403::test::ready(r, model)) return;
            if (printer) CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
            CHECK(mode(r, "PRO"));
            c1403::test::typeLines(r, {"10 LPRINT \"HELLO O0\":LPRINT 10", "20 PRINT 7"});
            CHECK(mode(r, "RUN"));
            r.line("type RUN");
            r.line("wait 6s");
            if (!printer) {
                CHECK(r.line("paper text").starts_with("refused"));
                continue;
            }
            CHECK(has(r.line("display-text"), "7."));
            r.line(std::string("key ") + c1403::modelOf(model)->resetKey);
            r.line("wait");
            CHECK(!has(command(r, "LLIST"), "ERROR"));
            r.line("wait 6s");
            const std::string text = r.line("paper text");
            CHECK(has(text, "HELLO O0\n"));
            CHECK(has(text, "10.\n"));
            CHECK(has(text, "10:LPRINT \"HELLO O0\":"));
            CHECK(has(text, "20:PRINT 7"));
        }
}
