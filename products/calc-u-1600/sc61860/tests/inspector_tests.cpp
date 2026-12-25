// The INSPECTOR's views of the PC-1403 (core/Debug/Inspect): through the
// harness's `inspect` on the real ROMs, after a cold boot of both models,
// with a program halted in a FOR loop and a GOSUB, and with devices on the
// 11-pin port; on made-up ROMs, the far call's bank stack and the views of
// a RAM the ROM never set up. The real-ROM tests are skipped without roms/.

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "HarnessRun1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/Pc140xMachine.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "debugger/Inspector.hpp"
#include "testing/TempFolder.hpp"

namespace {

using c1403::test::has;
using c1403::test::Run;

// A PC-1403H on made-up ROMs (every bank FF), its RAM as the board's cold
// start leaves it: empty.
struct Rig {
    std::vector<std::uint8_t> cpuRom = std::vector<std::uint8_t>(0x2000, 0x00);
    std::array<std::vector<std::uint8_t>, 4> banks;
    std::unique_ptr<c1403::Pc140xMachine> machine;
    const calcu::debugger::InspectorViews* views = nullptr;

    Rig() {
        for (auto& b : banks) b.assign(0x4000, 0xFF);
        const calcu::machine::MachineDescriptor& d = *c1403::catalogue().model(calcu::machine::ModelId{c1403::kPc1403H});
        const c1403::Model1403& model = *c1403::modelOf(c1403::kPc1403H);
        const std::span<const std::uint8_t> roms[] = {cpuRom, banks[0], banks[1], banks[2], banks[3]};
        machine = std::make_unique<c1403::Pc140xMachine>(d, std::nullopt, c1403::buildBoard(model, roms), model);
        calcu::machine::Machine& m = *machine;   // the interface's lookup by kind
        views = calcu::machine::first<calcu::debugger::InspectorViews>(m);
    }
    void poke(std::uint16_t a, std::initializer_list<std::uint8_t> bytes) {
        for (std::uint8_t b : bytes) machine->board().write(a++, b);
    }
    std::string text(const std::string& view) const {
        std::string s;
        if (auto lines = views->view(view))
            for (const std::string& l : *lines) s += l + "\n";
        return s;
    }
    bool enabled(const std::string& view) const {
        for (const auto& e : views->menu())
            if (e.name == view) return e.enabled;
        return false;
    }
};

} // namespace

TEST(inspector_menu_and_views_after_cold_boot) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1403H)) return;
    const std::string menu = r.line("inspect");
    CHECK(has(menu, "pointers: Pointers\n"));
    CHECK(has(menu, "sc61860: Memory ▸ SC61860 View\n"));
    CHECK(has(menu, "dump-program: Dump ▸ Program\n"));
    CHECK(has(menu, "dump-iram: Dump ▸ Internal RAM\n"));
    CHECK(!has(menu, "(not now)"));

    const std::string p = r.line("inspect pointers");
    CHECK(has(p, "│ Start         │ FF01 │ 8030 "));
    CHECK(has(p, "│ Variables     │ FF07 │ FB10 "));
    CHECK(has(p, "│ MEM           │      │ 31454 "));
    CHECK(has(p, "│ RAM size      │ FF1F │ 10                │ 32 KB "));
    CHECK(has(p, "20 21 22 23 24 25 │ intact"));
    CHECK(has(p, "│ Mode          │ FF16 │ 00                │ BASIC "));   // the OUT5–IA8 link is there
    CHECK(!has(p, "11-pin port"));   // nothing plugged in

    const std::string b = r.line("inspect basic");
    CHECK(has(b, "│ 8000–802F │    48 B │ small system RAM "));
    CHECK(has(b, "│ 8030–8031 │     2 B │ program (FF01 … FF03) "));
    CHECK(has(b, "│ 8032–FB0F │ 31454 B │ free "));
    CHECK(has(b, "MEM 31454 bytes free."));
    CHECK(has(r.line("inspect dump-program"), "── Program 8030–8031 ──\n8030: FF FF "));
    CHECK(has(r.line("inspect sc61860"), "│ 8000–FFFF │ RAM (32K) "));
    CHECK(has(r.line("inspect nothing"), "refused: No view nothing. The views: pointers, inventory,"));
}

// The PC-1403: 8 KB at E000, MEM 6878 (PC-1403-Memory-Map.md, RAM placement).
TEST(inspector_pc1403_eight_kilobytes) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1403)) return;
    CHECK(has(r.line("inspect basic"), "│ E032–FB0F │ 6878 B │ free "));
    const std::string v = r.line("inspect sc61860");
    CHECK(has(v, "│ 8000–DFFF │ RAM again   │ images of E000–FFFF "));
    CHECK(has(v, "│ E000–FFFF │ RAM (8K) "));
    const std::string inv = r.line("inspect inventory");
    CHECK(has(inv, "│    8K │ E000–FFFF │ again at 8000, A000 and C000 "));
    CHECK(has(r.line("inspect dump-small-system"), "── Small System RAM E000–E02F ──\nE000: 20 21 22 23 24 25 "));
}

// A program halted by STOP in a subroutine called from a FOR loop: the
// state byte, one FOR loop, one GOSUB level, the array area; the view's MEM
// is what MEM says.
TEST(inspector_halted_program) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1403H) || !c1403::test::mode(r, "PRO")) return;
    for (const char* l : {"10 DIM B(5):AB=3", "20 FOR I=1 TO 3:GOSUB 40", "30 NEXT I:END", "40 STOP:RETURN"}) {
        r.line(std::string("type ") + l);
        r.line("key enter");
    }
    if (!c1403::test::mode(r, "RUN")) return;
    CHECK(has(c1403::test::command(r, "RUN"), "BREAK IN 40"));
    const std::string p = r.line("inspect pointers");
    CHECK(has(p, "│ State         │ (35) │ 11                │ halted, program active "));
    CHECK(has(p, "│ FOR           │ FF35 │ 18                │ 1 open FOR loop of 5 "));
    CHECK(has(p, "│ GOSUB         │ FF36 │ AE                │ 1 GOSUB level of 10 "));
    CHECK(has(p, "│ Line          │ (3C) │") && has(p, "the running program's line number"));
    CHECK(has(r.line("inspect basic"), "arrays and two-letter variables (FF07 …)"));

    // MEM as the harness's own MEM test types it (harness_tests.cpp), the
    // BREAK message cleared first.
    r.line("key cce");
    r.line("wait");
    r.line("type MEM");
    r.line("wait");
    const std::string mem = r.line("display-text");
    std::string digits;   // the number on the display's line, after the reply's "done n" line
    for (char c : mem.substr(mem.find('\n') + 1))
        if (c >= '0' && c <= '9') digits += c;
        else if (!digits.empty()) break;
    CHECK(!digits.empty());
    CHECK(has(p, "│ MEM           │      │ " + digits + " "));
}

// The 11-pin port's devices in the inventory, and the port's rows of the
// pointers only while something is plugged in.
TEST(inspector_port11_devices) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1403H)) return;
    CHECK(has(r.line("inspect inventory"), "│ (nothing plugged in)"));
    CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    CHECK_EQ(r.line("attach disk-drive CE-140F"), std::string("done\n"));
    const std::string inv = r.line("inspect inventory");
    CHECK(has(inv, "│ CE-126P      │ printer │"));
    CHECK(has(inv, "│ CE-140F X:   │ floppy  │       │           │ no disk "));
    const std::string p = r.line("inspect pointers");
    CHECK(has(p, "│ 11-pin port "));
    CHECK(has(p, "│ FILES         │ FF97 │"));
    calcu::testing::TempFolder folder("c1403-inspector-host");
    CHECK_EQ(r.line("host-drive " + folder.str()), std::string("done\n"));
    const std::string both = r.line("inspect inventory");
    CHECK(has(both, "no disk; Y: is the host drive"));
    CHECK(has(both, "│ Host drive Y: │"));
}

// The far call's bank stack: two frames poked in, the newest first, each
// with the caller's bank and its return address (low byte first).
TEST(inspector_bank_stack_frames) {
    Rig rig;
    CHECK(rig.views != nullptr);
    if (!rig.views) return;
    rig.poke(0xFF72, {0x79, 0xFF});                     // last byte FF79: two frames
    rig.poke(0xFF74, {0x0A, 0x34, 0x12, 0x89, 0x78, 0x56});
    rig.poke(0xFF8F, {0x0B});
    const std::string v = rig.text("sc61860");
    CHECK(has(v, "│ 2     │ FF77 │ bank 09, ACK  │ 5678 in bank 09 │"));
    CHECK(has(v, "│ 1     │ FF74 │ bank 0A       │ 1234            │"));
    CHECK(v.find("│ 2 ") < v.find("│ 1 "));
    CHECK(has(v, "Bank stack depth 2 of 7 (FF72 = FF79)"));
    CHECK(has(v, "bank 0B (FF8F)."));
    rig.poke(0xFF72, {0x75, 0xFF});
    CHECK(has(rig.text("sc61860"), "Bank stack: FF72 = FF75, not a frame boundary"));
}

// A RAM the ROM never set up: no BASIC layout, the program dump not now.
TEST(inspector_pointers_not_set) {
    Rig rig;
    if (!rig.views) return;
    CHECK(!rig.enabled("dump-program"));
    CHECK(rig.enabled("dump-basic"));
    CHECK(has(rig.text("pointers"), "The BASIC pointers are not set."));
    CHECK(has(rig.text("basic"), "program and variables (the pointers are not set)"));
    CHECK(has(rig.text("dump-program"), "The BASIC pointers are not set."));
    CHECK(!rig.views->view("nothing"));
}

// The PC-1401 and PC-1402: no banks, no gate array, no small system RAM;
// the system RAM at 46A0-47FF; the views named as the PC-1403's where the
// machine has the same.
TEST(inspector_pc1401_generation_after_cold_boot) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    struct Case {
        const char* model;
        const char* start;
        const char* mem;
        const char* free;
    };
    for (const Case& c : {Case{"PC-1401", "3800", "3534", "│ 3802–45CF │ 3534 B │ free "},
                          Case{"PC-1402", "2000", "9678", "│ 2002–45CF │ 9678 B │ free "}}) {
        Run r;
        if (!c1403::test::ready(r, c.model)) return;
        const std::string menu = r.line("inspect");
        CHECK(has(menu, "pointers: Pointers\n"));
        CHECK(has(menu, "dump-system: Dump ▸ System RAM\n"));
        CHECK(!has(menu, "dump-small-system"));
        CHECK(!has(menu, "(not now)"));
        const std::string p = r.line("inspect pointers");
        CHECK(has(p, std::string("│ Start        │ 46E1 │ ") + c.start));
        CHECK(has(p, "│ Variables    │ 46FC │ 45D0 "));
        CHECK(has(p, std::string("│ MEM          │      │ ") + c.mem));
        CHECK(has(r.line("inspect basic"), c.free));
        CHECK(has(r.line("inspect dump-system"), "── System RAM 45D0–47FF ──\n"));
        CHECK(has(r.line("inspect dump-display"), "── Display RAM 6000–60BF ──\n"));
        const std::string v = r.line("inspect sc61860");
        CHECK(has(v, "│ 8000–FFFF │ BASIC ROM "));
        CHECK(!has(v, "bank"));
        CHECK(has(r.line("inspect inventory"), "│ CPU ROM              │ ROM  │    8K │ 0000–1FFF │ the SC61860A08's mask ROM "));
    }
}

// A PC-1402 program halted by STOP two GOSUBs deep in a FOR loop: the
// levels, the GOSUB stack in the display RAM, the array area; the view's
// MEM is what MEM says.
TEST(inspector_pc1402_halted_program) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1402)) return;
    CHECK(c1403::test::mode(r, "PRO"));
    c1403::test::typeLines(r, {"10 DIM B(3):GOSUB 20", "20 FOR I=1 TO 2:GOSUB 30", "30 STOP"});
    CHECK(c1403::test::mode(r, "RUN"));
    c1403::test::typeLines(r, {"RUN"});
    CHECK(has(r.line("display-text"), "BREAK IN 30"));
    const std::string p = r.line("inspect pointers");
    CHECK(has(p, "│ FOR          │ 46F3 │ 18    │ 1 open FOR loop of 5 "));
    CHECK(has(p, "│ GOSUB        │ 46F4 │ 6C    │ 2 GOSUB levels of 10 "));
    CHECK(has(p, "│ Variables    │ 46FC │ 45A9 "));
    CHECK(has(p, "│ MEM          │      │ 9607 "));
    const std::string v = r.line("inspect sc61860");
    CHECK(has(v, "│ 2     │ 606A │ 201E "));
    CHECK(has(v, "│ 1     │ 6068 │ 2010 "));
    CHECK(has(v, "GOSUB stack depth 2 of 10 (46F4 = 6C)."));
    CHECK(has(r.line("inspect basic"), "│ 45A9–45CF │   39 B │ arrays and two-letter variables (46FC …) "));
    c1403::test::typeLines(r, {"MEM"});
    CHECK(has(r.line("display-text"), "9607."));
}

// The PC-1421 works out a loan of 1000 over 12 periods at 1 %: each key's
// mark lights (FIN, BGN, STAT, PRN, INT, BAL, the sum sign), and the views
// show the financial values below the fixed variables at 4580.
TEST(inspector_pc1421_loan) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1421), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1421)) return;
    const auto press = [&r](std::initializer_list<const char*> keys) {
        for (const char* k : keys) {
            CHECK(r.done(std::string("key ") + k));
            CHECK(r.done("wait"));
        }
        return r.line("display-text");
    };
    CHECK(has(r.line("inspect pointers"), "│ Variables    │ 46FC │ 4580 "));
    CHECK(has(press({"cal"}), "indicators: FIN\n"));
    CHECK(has(press({"cal"}), "indicators: STAT\n"));
    CHECK(has(press({"cal", "cal"}), "indicators: FIN\n"));
    CHECK(has(press({"shift", "cst"}), "indicators: BGN FIN\n"));
    CHECK(has(press({"shift", "cst"}), "indicators: FIN\n"));
    CHECK(has(press({"1", "2", "fin-n", "1", "fin-i", "1", "0", "0", "0", "pv", "comp", "pmt"}), "-88.84878868"));
    std::string d = press({"1", "amrt"});
    CHECK(has(d, "-78.84878868") && has(d, "indicators: FIN PRN\n"));
    d = press({"amrt"});
    CHECK(has(d, "-10.") && has(d, "indicators: FIN INT\n"));
    d = press({"amrt"});
    CHECK(has(d, "921.1512113") && has(d, "indicators: FIN BAL\n"));
    d = press({"1", "p1p2", "3", "p1p2", "acc"});
    CHECK(has(d, "-238.9197146") && has(d, "indicators: FIN PRN SUM\n"));
    CHECK(has(press({"acc"}), "indicators: FIN INT SUM\n"));
    const std::string b = r.line("inspect basic");
    CHECK(has(b, "│ 44F9–457F │  135 B │ arrays and two-letter variables (46FC …) "));
    CHECK(has(b, "│ 4580–464F │  208 B │ fixed variables Z … A "));
    CHECK(has(b, "│ 4650–469F │   80 B │ financial work cells and flags "));
    CHECK(has(r.line("inspect dump-system"), "── System RAM 4580–47FF ──\n"));
    CHECK(has(r.line("inspect inventory"), "the SC61860A12's mask ROM "));
}

// The PC-1261 stopped two FOR loops and two subroutines deep: its cells in
// 6600-67FF, the display RAM's two halves, the areas before and after BASIC.
TEST(inspector_pc1261_views) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1261), c1403::test::noRoms(c1403::kPc1261));
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1261)) return;
    CHECK(r.done("wait 1s"));   // the cold start goes on behind the prompt
    CHECK(has(r.line("inspect pointers"), "│ MEM          │      │ 9342 "));   // Sharp's manual, 64FF - 4081
    CHECK(r.done("key mode"));
    CHECK(r.done("wait"));
    for (const char* line : {"10 WAIT 5:DIM B(3):FOR I=1 TO 3:GOSUB 30", "20 END", "30 FOR J=1 TO 2:GOSUB 40", "40 STOP"}) {
        CHECK(r.done(std::string("type ") + line));
        CHECK(r.done("key enter"));
        CHECK(r.done("wait"));
    }
    CHECK(has(r.line("inspect pointers"), "PRO"));
    CHECK(r.done("key mode"));
    CHECK(r.done("wait"));
    CHECK(r.done("type RUN"));
    CHECK(r.done("key enter"));
    CHECK(r.done("wait 1s"));
    const std::string p = r.line("inspect pointers");
    CHECK(has(p, "│ Start        │ 66E1 │ 4080 "));
    CHECK(has(p, "│ Variables    │ 66FC │ 64D9 "));
    CHECK(has(p, "2 open FOR loops of 5"));
    CHECK(has(p, "2 GOSUB levels of 10"));
    CHECK(has(p, "│ Mode         │ 203C │ 08    │ RUN "));
    CHECK(has(p, "│ WAIT         │ 66E5 │ 0005  │"));
    const std::string b = r.line("inspect basic");
    CHECK(has(b, "│ 4000–407F │  128 B │ easy simulation programs "));
    CHECK(has(b, "│ 64D9–64FF │   39 B │ arrays and two-letter variables (66FC …) "));
    CHECK(has(b, "│ 6500–65CF │  208 B │ fixed variables Z … A "));
    CHECK(has(b, "│ 65D0–65FF │   48 B │ RESERVE keys "));
    CHECK(has(r.line("inspect sc61860"), "GOSUB stack depth 2 of 10 (66F4 = 87)."));
    CHECK(has(r.line("inspect inventory"), "the SC61860A11's mask ROM "));
    const std::string d = r.line("inspect dump-display");
    CHECK(has(d, "Display RAM 2000–20BF") && has(d, "Display RAM 2800–28BF"));
}

// The PC-1350 and the PC-1350J: BASIC starts in the machine's own RAM or on
// the card, MEM is the manual's (3070, 11262, 19454), and the ROM's angle,
// WAIT and model cells are named.
TEST(inspector_pc1350_after_cold_boot) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1350), c1403::test::noRoms(c1403::kPc1350));
    struct Case {
        const char* model;
        const char* card;
        const char* start;
        const char* mem;
        const char* space;
    };
    for (const Case& c : {Case{"PC-1350", "", "6030", "3070", "│ 2000–5FFF │ open bus "},
                          Case{"PC-1350", "RAM-8K", "4030", "11262", "│ 2000–3FFF │ image of the RAM card "},
                          Case{"PC-1350J", "RAM-16K", "2030", "19454", "│ 2000–5FFF │ RAM card (16K) "}}) {
        Run r;
        CHECK(r.done(std::string("model ") + c.model));
        if (*c.card) CHECK(r.done(std::string("attach slot-1 ") + c.card));
        CHECK(r.done("wait"));
        const std::string menu = r.line("inspect");
        CHECK(has(menu, "dump-small-system: Dump ▸ RAM Header\n"));
        CHECK(!has(menu, "(not now)"));
        const std::string p = r.line("inspect pointers");
        CHECK(has(p, std::string("│ 6F01 │ ") + c.start));
        CHECK(has(p, std::string("│      │ ") + c.mem + " "));
        CHECK(has(p, "│ 6F07 │ 6C30 "));
        CHECK(has(p, *c.card ? ", MEM \"B\"" : "RAM from 6000, MEM \"B\""));
        CHECK(has(p, std::string(c.model) == "PC-1350J" ? "Japanese model" : "export model"));
        CHECK(has(p, "DEGREE"));
        CHECK(has(r.line("inspect sc61860"), c.space));
        CHECK(has(r.line("inspect inventory"), *c.card ? "│ RAM card " : "│ (empty) "));
        const std::string d = r.line("inspect dump-display");
        CHECK(has(d, "── Display RAM 7000–70BF ──\n") && has(d, "── Display RAM 7800–78BF ──\n"));
    }
}

// Halted by STOP two GOSUBs deep in two FOR loops, with program and
// variables on the card (MEM "C"): the levels, the return addresses, and the
// RAM between card and fixed variables, which BASIC then leaves alone.
TEST(inspector_pc1350_halted_program) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1350), c1403::test::noRoms(c1403::kPc1350));
    Run r;
    CHECK(r.done("model PC-1350"));
    CHECK(r.done("attach slot-1 RAM-8K"));
    CHECK(r.done("wait"));
    c1403::test::typeLines(r, {"MEM \"C\""});
    CHECK(r.done("key mode"));
    c1403::test::typeLines(r, {"10 WAIT 77:DIM Q(3):FOR I=1 TO 9:GOSUB 100", "20 NEXT I:END",
                               "100 FOR J=1 TO 3:GOSUB 200", "200 STOP"});
    // A new line sets MEM "B" again [ROM:pc1350/bas-1350.rom@BB42].
    CHECK(r.done("key mode"));
    c1403::test::typeLines(r, {"MEM \"C\"", "RUN"});
    CHECK(has(r.line("display-text"), "BREAK IN 200"));
    const std::string p = r.line("inspect pointers");
    CHECK(has(p, "2 open FOR loops of 5"));
    CHECK(has(p, "2 GOSUB levels of 10"));
    CHECK(has(p, "│ 70B3 │ 004D "));
    CHECK(has(p, "MEM \"C\""));
    const std::string v = r.line("inspect sc61860");
    CHECK(has(v, "│ 1     │ 7090 │ 404C "));
    CHECK(has(v, "GOSUB stack depth 2 of 10 (6F2C = 94)."));
    const std::string b = r.line("inspect basic");
    CHECK(has(b, "│ 5FD9–5FFF │"));
    CHECK(has(b, "│ 6000–6C2F │"));
}

// The PC-1460: the PC-1403's rows, its RAM the card, its banks from 00; without
// a card only what needs no RAM.
TEST(inspector_pc1460_card) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1460), c1403::test::noRoms(c1403::kPc1460));
    struct Case {
        const char* card;
        const char* start;
        const char* mem;
        const char* space;
    };
    for (const Case& c : {Case{"RAM-32K", "8030", "31454", "│ 8000–FFFF │ RAM card (32K) "},
                          Case{"RAM-8K", "E030", "6878", "│ E000–FFFF │ RAM card (8K) "},
                          Case{"RAM-2K", "F830", "734", "│ F800–FFFF │ RAM card (2K) "}}) {
        Run r;
        CHECK(r.done("model PC-1460"));
        CHECK(r.done(std::string("attach slot-1 ") + c.card));
        CHECK(r.done("wait"));
        CHECK(r.done("key y"));
        CHECK(r.done("wait"));
        CHECK(!has(r.line("inspect"), "(not now)"));
        const std::string p = r.line("inspect pointers");
        CHECK(has(p, std::string("│ FF01 │ ") + c.start));
        CHECK(has(p, std::string("│ MEM           │      │ ") + c.mem + " "));
        CHECK(has(p, "20 21 22 23 24 25 │ intact"));
        const std::string inv = r.line("inspect inventory");
        CHECK(has(inv, "the SC61860A29's mask ROM"));
        CHECK(has(inv, "│ ROM bank 00 ") && has(inv, "│ ROM bank 03 ") && !has(inv, "ROM bank 08"));
        CHECK(has(inv, "│ RAM card "));
        CHECK(has(r.line("inspect sc61860"), c.space));
    }
    Run r;
    CHECK(r.done("model PC-1460"));
    CHECK(r.done("wait"));
    CHECK(has(r.line("inspect"), "pointers: Pointers (not now)"));
    CHECK(has(r.line("inspect pointers"), "No RAM card in the slot."));
    CHECK(has(r.line("inspect inventory"), "│ (empty) "));
    CHECK(has(r.line("inspect sc61860"), "│ 8000–FFFF │ open bus "));
}
