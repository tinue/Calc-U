// The real ROM on the PC-1403H and the PC-1403: the RAM the ROM finds
// after MEMORY ALL CLEAR O.K.? and ENTER (the displays on the way are the
// golden run boot-1403h's); the trace records of the first instructions.
// The PC-1401 and PC-1402: the RAM their ROM finds, BASIC, reset, POWER;
// the PC-1421 the same, with its own variables and symbols. The PC-1360
// with an 8 KB card: its cold start, BASIC in RUN and PRO. The PC-1261:
// every key against its ROM's key table, the slide switch, both lines. The
// PC-1460: every card size, its power switch; none: an asterisk. The PC-1350: its
// memory without and with a card, every key, the program kept, the export
// link.
// Skipped without roms/.

#include <cstdio>
#include <initializer_list>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "Machine/Pc140xMachine.hpp"
#include "Machine/TraceRecords.hpp"
#include "peripherals/Controls.hpp"
#include "HarnessRun1403.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "debugger/Inspector.hpp"
#include "debugger/TraceFormat.hpp"

using namespace calcu::machine;

namespace {

struct Booted {
    calcu::roms::LookupResult roms = c1403::test::roms();
    c1403::DisplayFont1403 font = c1403::displayFont(roms.set.get());
    std::unique_ptr<Machine> machine;
    const char* model;
    std::optional<VariantId> variant;

    explicit Booted(const char* m = c1403::kPc1403H, std::optional<VariantId> v = {}) : model(m), variant(std::move(v)) {}

    bool build() {
        if (!roms.ok()) return false;
        machine = c1403::test::buildMachine(roms, model, nullptr, 0, variant);
        return machine != nullptr;
    }
    std::string text() {
        const auto t = *c1403::readDisplay(machine->readDisplay(), font, machine->descriptor());
        return t.on && !t.rows.empty() ? t.rows[0] : std::string("(display off)");
    }
    // Every row, one per line.
    std::string screen() {
        const auto t = *c1403::readDisplay(machine->readDisplay(), font, machine->descriptor());
        std::string out;
        for (const std::string& r : t.rows) out += r + "\n";
        return t.on ? out : std::string("(display off)");
    }
    // As a user, each key once the ROM has seen the last one go: it counts
    // empty scans first and takes a key before that for the last one held.
    void waitReady() {
        for (int i = 0; i < 100 && !machine->isKeyReady(); ++i) machine->advance(machine->descriptor().tickRate / 100);
    }
    void type(std::initializer_list<const char*> keys) {
        for (const char* k : keys) {
            waitReady();
            press(k);
        }
    }
    void power(bool on) {
        first<calcu::peripherals::Controls>(*machine)->set(ControlId{c1403::Pc140xMachine::kPowerSwitch}, on);
    }
    // Runs until the display shows `want`, at most `seconds`.
    bool runUntil(const std::string& want, double seconds) {
        const Ticks step = machine->descriptor().tickRate / 10;
        for (double s = 0; s < seconds; s += 0.1) {
            machine->advance(step);
            if (screen().find(want) != std::string::npos) return true;
        }
        return false;
    }
    std::string lit() {
        std::string on;
        for (const auto& i : machine->readDisplay().indicators)
            if (i.on) on += (on.empty() ? "" : " ") + i.name;
        return on;
    }
    std::uint8_t peek(std::uint16_t a) { return static_cast<c1403::Pc140xMachine&>(*machine).board().peek(a); }
    void press(const char* key) {
        const Ticks t = machine->descriptor().tickRate / 10;
        machine->keyDown(KeyId{key});
        machine->advance(t);
        machine->keyUp(KeyId{key});
        machine->advance(t);
    }
};

} // namespace

// The PC-1403 asks the same; ALL RESET finds its 8 KB: the probe of bank 0A
// keeps 04 at FF1F (extrom0a.bin@457F, the third size, E000), the CPU ROM
// makes it RAM base E0 (introm.bin@1181), and the BASIC start FF01/FF02 is
// E030.
TEST(pc1403_cold_boot_finds_8_kb) {
    Booted b(c1403::kPc1403);
    SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
    b.machine->coldBoot();
    CHECK(b.runUntil("MEMORY ALL CLEAR O.K.?", 5.0));
    CHECK_EQ(b.text(), std::string(" MEMORY ALL CLEAR O.K.?"));
    b.press("enter");
    CHECK(b.runUntil("0.", 3.0));
    CHECK_EQ(b.text(), std::string("                  0."));
    CHECK_EQ(b.peek(0xFF1F), 0x04);
    CHECK_EQ(b.peek(0xFF01), 0x30);
    CHECK_EQ(b.peek(0xFF02), 0xE0);
}

// The PC-1403H's probe finds 32 KB: 10 at FF1F, BASIC from 8030.
TEST(pc1403h_cold_boot_finds_32_kb) {
    Booted b;
    SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
    b.machine->coldBoot();
    CHECK(b.runUntil("MEMORY ALL CLEAR O.K.?", 5.0));
    b.press("enter");
    CHECK(b.runUntil("0.", 3.0));
    CHECK_EQ(b.peek(0xFF1F), 0x10);
    CHECK_EQ(b.peek(0xFF01), 0x30);
    CHECK_EQ(b.peek(0xFF02), 0x80);
}

// Reset is the RESET button pressed with C·CE held: the ROM finds a key
// held (bank 0A 4104) and keeps the RAM, memory M with it; no MEMORY ALL
// CLEAR O.K.?
TEST(pc1403h_reset_keeps_the_ram) {
    Booted b;
    SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
    b.machine->coldBoot();
    CHECK(b.runUntil("MEMORY ALL CLEAR O.K.?", 5.0));
    b.press("enter");
    CHECK(b.runUntil("0.", 3.0));
    for (const char* k : {"4", "2", "xm", "cce"}) b.press(k);
    CHECK(b.runUntil(" 0.", 3.0));
    b.machine->reset();
    CHECK(!b.runUntil("MEMORY ALL CLEAR", 3.0));
    b.press("rm");
    CHECK(b.runUntil("42.", 3.0));
    CHECK_EQ(b.text(), std::string("                 42."));
}

TEST(pc1403h_trace_of_the_cold_start) {
    Booted b;
    SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
    auto* records = first<c1403::TraceRecords>(*b.machine);
    CHECK(records != nullptr);
    std::vector<std::uint8_t> out;
    CHECK(records->begin(out));
    b.machine->coldBoot();
    b.machine->advance(20'000);
    records->take(out, ~0ull);
    records->end(out);
    const auto header = calcu::debugger::readTraceHeader(out);
    CHECK(header.has_value());
    if (!header) return;
    CHECK_EQ(header->magic, c1403::kTraceMagic);
    CHECK_EQ(header->version, c1403::kTraceVersion);
    std::size_t at = calcu::debugger::kTraceHeaderBytes;
    auto start = calcu::debugger::nextTraceRecord(out, at);
    CHECK(start && start->type == calcu::debugger::kTraceSessionStart && start->payload.size() == 12);
    // The first instruction is at 0000 (the reset: WAIT E0).
    auto reset = calcu::debugger::nextTraceRecord(out, at);
    CHECK(reset && reset->type == c1403::kRecordInstruction && reset->payload.size() == c1403::kInstructionPayloadBytes);
    if (!reset || reset->payload.size() != c1403::kInstructionPayloadBytes) return;
    CHECK_EQ(reset->payload[8], 0x00);    // PC
    CHECK_EQ(reset->payload[9], 0x00);
    CHECK_EQ(reset->payload[11], 0x4E);   // the opcode
    std::uint32_t instructions = 1;
    std::optional<calcu::debugger::TraceRecordView> last;
    while (auto rec = calcu::debugger::nextTraceRecord(out, at)) {
        if (rec->type == c1403::kRecordInstruction) ++instructions;
        last = rec;
    }
    CHECK_EQ(at, out.size());
    CHECK(last && last->type == calcu::debugger::kTraceSessionEnd && last->payload.size() == 4);
    if (!last || last->payload.size() != 4) return;
    CHECK_EQ(static_cast<std::uint32_t>(last->payload[0] | last->payload[1] << 8 | last->payload[2] << 16 |
                                        static_cast<std::uint32_t>(last->payload[3]) << 24),
             instructions);
}

// The PC-1401's ROM probes its RAM at cold start (bas-1401.rom@8AD3) and
// goes to the CAL display without asking: BASIC from 3800 (PC-1401) or 2000
// (PC-1402), MEM the manual's 3534 and 9678 bytes (PC-1401-Memory-Map.md).
TEST(pc1401_generation_cold_boot_finds_its_ram) {
    struct Case {
        const char* model;
        std::uint8_t basicHigh;
        const char* mem;
    };
    for (const Case& c : {Case{c1403::kPc1401, 0x38, "3534."}, Case{c1403::kPc1402, 0x20, "9678."}}) {
        Booted b(c.model);
        SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
        b.machine->coldBoot();
        CHECK(b.runUntil("0.", 1.0));
        CHECK_EQ(b.text(), std::string("          0."));
        CHECK_EQ(b.peek(0x46E1), 0x00);
        CHECK_EQ(b.peek(0x46E2), c.basicHigh);
        b.press("basic");
        b.press("basic");
        for (const char* k : {"m", "e", "m", "enter"}) b.press(k);
        CHECK(b.runUntil(c.mem, 1.0));
    }
}

// The keys reach the ROM through the matrix: a line typed in PRO, run in RUN.
// Reset keeps the program; the POWER switch at OFF powers the CPU down and
// the display off, at ON the machine wakes in CAL with the RAM kept.
TEST(pc1401_runs_basic_and_keeps_it_through_reset_and_power) {
    Booted b(c1403::kPc1401);
    SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
    b.machine->coldBoot();
    CHECK(b.runUntil("0.", 1.0));
    b.press("basic");
    b.press("basic");
    for (const char* k : {"1", "0", "p", "r", "i", "n", "t", "spc", "7", "mul", "6", "enter"}) b.press(k);
    b.press("basic");
    for (const char* k : {"r", "u", "n", "enter"}) b.press(k);
    CHECK(b.runUntil("42.", 1.0));
    auto& pc = static_cast<c1403::Pc140xMachine&>(*b.machine);
    b.power(false);
    b.machine->advance(b.machine->descriptor().tickRate);
    CHECK(pc.board().cpu().off());
    CHECK(!b.machine->readDisplay().on);
    b.power(true);
    CHECK(b.runUntil("0.", 1.0));
    b.machine->reset();
    CHECK(b.runUntil("0.", 2.0));
    b.press("basic");
    b.press("basic");
    for (const char* k : {"l", "i", "s", "t", "enter"}) b.press(k);
    CHECK(b.runUntil("10:PRINT 7*6", 1.0));
}

// The PC-1421 boots its own ROMs as the PC-1401: BASIC from
// 3800, MEM 3454 (the fixed variables and the financial registers are
// below 46A0: PC-1401-Memory-Map.md); RUN and PRO light its symbols; a line
// typed with ( and ) on RM and M+ runs.
TEST(pc1421_cold_boot_runs_basic) {
    Booted b(c1403::kPc1421);
    SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
    CHECK_EQ(b.machine->descriptor().tickRate, 256'000u);
    b.machine->coldBoot();
    CHECK(b.runUntil("0.", 1.0));
    CHECK_EQ(b.peek(0x46E1), 0x00);
    CHECK_EQ(b.peek(0x46E2), 0x38);
    const auto lit = [&](const char* name) {
        for (const auto& i : b.machine->readDisplay().indicators)
            if (i.name == name) return i.on;
        return false;
    };
    b.press("basic");
    CHECK(lit("RUN"));
    for (const char* k : {"m", "e", "m", "enter"}) b.press(k);
    CHECK(b.runUntil("3454.", 1.0));
    b.press("basic");
    CHECK(lit("PRO"));
    CHECK(!lit("RUN"));
    for (const char* k : {"1", "0", "p", "r", "i", "n", "t", "spc", "rm", "1", "plus", "2", "mplus", "mul", "1", "4",
                          "enter"})
        b.press(k);
    b.press("basic");
    for (const char* k : {"r", "u", "n", "enter"}) b.press(k);
    CHECK(b.runUntil("42.", 1.0));
}

// The PC-1360 with a 32 KB card in slot 1: the ROM finds it, asks whether
// to clear it, Y gives RUN mode with BASIC from 8030 (FFD7/FFD8); the
// export jumper (KS8 to IA7) leaves FFEC b7 clear; 1+1 in RUN, then MODE
// to PRO.
TEST(pc1360_cold_boot_and_basic) {
    Booted b(c1403::kPc1360);
    SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
    b.machine->coldBoot();
    CHECK(b.runUntil("RAM CARD S1 CLEAR O.K. ?", 5.0));
    b.press("y");
    CHECK(b.runUntil("RUN MODE\n>", 3.0));
    CHECK_EQ(b.peek(0xFFD7), 0x30);
    CHECK_EQ(b.peek(0xFFD8), 0x80);
    CHECK_EQ(b.peek(0xFFEC) & 0x80, 0);
    b.type({"1", "plus", "1", "enter"});
    CHECK(b.runUntil("2.", 2.0));
    b.press("mode");
    CHECK(b.runUntil("PROGRAM MODE", 2.0));
}

// The PC-1360's POWER switch at OFF joins IA7 and IA8 as the PC-1403's:
// its key wait powers the CPU down with the display off; at ON it starts
// again and the program on the card is kept.
TEST(pc1360_power_switch_keeps_the_card) {
    Booted b(c1403::kPc1360);
    SKIP_UNLESS(b.build(), c1403::test::kNoRoms);
    b.machine->coldBoot();
    CHECK(b.runUntil("RAM CARD S1 CLEAR O.K. ?", 5.0));
    b.press("y");
    CHECK(b.runUntil("RUN MODE\n>", 3.0));
    b.type({"mode"});
    CHECK(b.runUntil("PROGRAM MODE", 2.0));
    b.type({"1", "0", "p", "r", "i", "n", "t", "spc", "7", "mul", "6", "enter"});
    auto& pc = static_cast<c1403::Pc140xMachine&>(*b.machine);
    b.power(false);
    b.machine->advance(b.machine->descriptor().tickRate);
    CHECK(pc.board().cpu().off());
    CHECK(!b.machine->readDisplay().on);
    b.power(true);
    CHECK(b.runUntil("RUN MODE", 3.0));
    b.type({"mode", "l", "i", "s", "t", "enter"});
    CHECK(b.runUntil("10:PRINT 7*6", 2.0));
}

// The PC-1261 asks nothing: RUN mode, BASIC from 4080. Every
// key gives the byte its ROM's key table has for its place in the scan
// ([ROM:pc1261/bas-1261.rom@83A0], the last value in 662C).
TEST(pc1261_every_key_gives_its_code) {
    Booted b(c1403::kPc1261);
    SKIP_UNLESS(b.build(), c1403::test::kNoPc1261Roms);
    b.machine->coldBoot();
    CHECK(b.runUntil(">", 2.0));
    b.machine->advance(b.machine->descriptor().tickRate);   // the cold start goes on behind it
    CHECK_EQ(b.peek(0x66E1), 0x80);
    CHECK_EQ(b.peek(0x66E2), 0x40);
    struct Code {
        const char* key;
        int value;
    };
    std::vector<Code> codes = {{"shift", 0x10}, {"def", 0x12}, {"cce", 0x02},  {"up", 0x04},   {"down", 0x05},
                               {"right", 0x0E}, {"left", 0x0F}, {"enter", 0x0D}, {"spc", 0x20},  {"plus", 0x2B},
                               {"minus", 0x2D}, {"mul", 0x2A},  {"div", 0x2F},   {"dot", 0x2E},  {"eq", 0x3D}};
    static const char kPlain[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::vector<std::string> names;
    for (const char* p = kPlain; *p; ++p) names.emplace_back(1, *p);
    for (const std::string& n : names) codes.push_back({n.c_str(), n[0] >= 'a' ? n[0] - 0x20 : n[0]});
    CHECK_EQ(codes.size() + 5, c1403::Sc61860Keyboard::names(c1403::Sc61860Keyboard::pc1261()).size());
    for (const Code& c : codes) {
        b.type({c.key});
        if (b.peek(0x662C) != c.value) std::fprintf(stderr, "  key %s\n", c.key);
        CHECK_EQ(b.peek(0x662C), c.value);
        if (std::string(c.key) == "shift" || std::string(c.key) == "def") {
            b.type({c.key});   // off again
        }
    }
}

// The PC-1261's slide switch: each position lights its symbol, and OFF
// turns the CPU off; back on, the program is still there. A line longer than
// 24 characters goes on in the second line of the display.
TEST(pc1261_slide_switch_and_two_lines) {
    Booted b(c1403::kPc1261);
    SKIP_UNLESS(b.build(), c1403::test::kNoPc1261Roms);
    b.machine->coldBoot();
    CHECK(b.runUntil(">", 2.0));
    b.machine->advance(b.machine->descriptor().tickRate);   // the cold start goes on behind it
    const auto lit = [&] {
        std::string on;
        for (const auto& i : b.machine->readDisplay().indicators)
            if (i.on && (i.name == "RUN" || i.name == "PRO" || i.name == "RSV")) on += i.name;
        return on;
    };
    CHECK_EQ(lit(), std::string("RUN"));
    const auto slide = [&](const char* position) {
        b.type({position});
        b.machine->advance(b.machine->descriptor().tickRate / 4);
    };
    slide("rsv");
    CHECK_EQ(lit(), std::string("RSV"));
    slide("pro");
    CHECK_EQ(lit(), std::string("PRO"));
    b.type({"1", "0", "p", "r", "i", "n", "t", "spc", "7", "mul", "6", "enter"});
    auto& pc = static_cast<c1403::Pc140xMachine&>(*b.machine);
    b.power(false);
    b.machine->advance(b.machine->descriptor().tickRate);
    CHECK(pc.board().cpu().off());
    CHECK(!b.machine->readDisplay().on);
    b.power(true);
    CHECK(b.runUntil(">", 3.0));
    CHECK_EQ(lit(), std::string("PRO"));
    b.type({"run", "r", "u", "n", "enter"});
    CHECK(b.runUntil("42.", 1.0));
    b.type({"cce"});
    for (int i = 0; i < 26; ++i) b.type({i < 24 ? "a" : "b"});
    CHECK(b.screen().starts_with("AAAAAAAAAAAAAAAAAAAAAAAA\nBB"));
}

// The PC-1460 finds a fresh card of every size, asks before
// it clears it, and has BASIC from the card's start + 30 [FF01].
TEST(pc1460_finds_every_card_size) {
    Booted b(c1403::kPc1460);
    SKIP_UNLESS(b.build(), c1403::test::kNoPc1460Roms);
    auto& board = static_cast<c1403::Pc140xMachine&>(*b.machine).board();
    for (const std::size_t size : {0x800u, 0x1000u, 0x2000u, 0x4000u, 0x8000u}) {
        CHECK(board.cardSlots()->setCard(0, std::vector<std::uint8_t>(size, 0)));
        b.machine->coldBoot();
        CHECK(b.runUntil("MEMORY ALL CLEAR O.K.?", 3.0));
        b.press("enter");
        CHECK(b.runUntil("0.", 2.0));
        CHECK_EQ(b.peek(0xFF01) | b.peek(0xFF02) << 8, static_cast<int>(0x10030 - size));
    }
    board.cardSlots()->takeCard(0);
    b.machine->coldBoot();
    CHECK(b.runUntil("*", 3.0));
    b.machine->advance(b.machine->descriptor().tickRate);
    CHECK(b.text().find("CLEAR") == std::string::npos);
}

// LOCK (matrix code 1A) keeps SHIFT for every key until it is pressed again
// [ROM:pc1460/extrom00.bin@50E8]; the SHIFT key alone goes off with the next.
TEST(pc1460_lock_key_locks_shift) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1460), c1403::test::kNoPc1460Roms);
    c1403::test::Run r;
    if (!c1403::test::ready(r, c1403::kPc1460)) return;
    const auto shown = [&] { return r.line("display-text"); };
    CHECK(c1403::test::mode(r, "RUN"));
    CHECK(r.done("key lock"));
    CHECK(r.done("wait"));
    CHECK(c1403::test::has(shown(), "SHIFT"));
    CHECK(r.done("key q e"));
    CHECK(r.done("wait"));
    CHECK(c1403::test::has(shown(), "!#") && c1403::test::has(shown(), "SHIFT"));
    CHECK(r.done("key lock"));
    CHECK(r.done("wait"));
    CHECK(!c1403::test::has(shown(), "SHIFT"));
    CHECK(r.done("key shift q e"));
    CHECK(r.done("wait"));
    CHECK(c1403::test::has(shown(), "!#!E") && !c1403::test::has(shown(), "SHIFT"));
}

// Its POWER switch off and on keeps the card's program; so does the card as
// cardSwitchedOff gives it, taken out while the CPU runs.
TEST(pc1460_card_keeps_its_program) {
    Booted b(c1403::kPc1460);
    SKIP_UNLESS(b.build(), c1403::test::kNoPc1460Roms);
    b.machine->coldBoot();
    CHECK(b.runUntil("MEMORY ALL CLEAR O.K.?", 3.0));
    b.press("enter");
    CHECK(b.runUntil("0.", 2.0));
    b.type({"basic", "basic", "1", "0", "p", "r", "i", "n", "t", "spc", "7", "mul", "6", "enter"});
    b.machine->advance(b.machine->descriptor().tickRate);
    auto& pc = static_cast<c1403::Pc140xMachine&>(*b.machine);
    b.power(false);
    b.machine->advance(b.machine->descriptor().tickRate);
    CHECK(pc.board().cpu().off());
    b.power(true);
    CHECK(b.runUntil("0.", 3.0));
    b.machine->advance(b.machine->descriptor().tickRate);
    b.type({"basic", "basic", "l", "i", "s", "t", "enter"});
    CHECK(b.runUntil("10:PRINT 7*6", 2.0));
    std::vector<std::uint8_t> card = pc.board().cardSlots()->cardSwitchedOff(0);
    Booted other(c1403::kPc1460);
    CHECK(other.build());
    other.machine->coldBoot();
    CHECK(other.runUntil("MEMORY ALL CLEAR O.K.?", 3.0));
    other.press("enter");
    CHECK(other.runUntil("0.", 2.0));
    other.power(false);
    other.machine->advance(other.machine->descriptor().tickRate);
    CHECK(static_cast<c1403::Pc140xMachine&>(*other.machine).board().cardSlots()->setCard(0, std::move(card)));
    other.power(true);
    CHECK(other.runUntil("0.", 3.0));
    other.machine->advance(other.machine->descriptor().tickRate);
    other.type({"basic", "basic", "l", "i", "s", "t", "enter"});
    CHECK(other.runUntil("10:PRINT 7*6", 2.0));
}

// A key typed right after the slide has moved is not lost: the ROM's key wait
// takes the move first.
TEST(pc1261_typing_follows_the_slide_switch) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1261), c1403::test::kNoPc1261Roms);
    for (const char* moves : {"pro run", "mode mode", "rsv run", "pro rsv mode"}) {
        c1403::test::Run r;
        if (!c1403::test::ready(r, c1403::kPc1261)) return;
        std::istringstream keys(moves);
        for (std::string key; keys >> key;) CHECK(r.done("key " + key));
        CHECK(r.done("type 6*7"));
        CHECK(r.done("wait"));
        CHECK_EQ(r.line("expect 42."), std::string("done\n"));
    }
}

// The PC-1261's MODE: RUN and PRO in turn, SHIFT and MODE to RSV, from there
// back to RUN; the ROM clears SHIFT when the slide moved.
TEST(pc1261_mode_moves_the_slide_switch) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1261), c1403::test::kNoPc1261Roms);
    c1403::test::Run r;
    if (!c1403::test::ready(r, c1403::kPc1261)) return;
    const auto after = [&](const char* keys) {
        CHECK(r.done(keys));
        CHECK(r.done("wait"));
        const std::string shown = r.line("display-text");
        return shown.substr(shown.find("indicators: "), shown.find("\nnot text") - shown.find("indicators: "));
    };
    CHECK_EQ(after("key mode"), std::string("indicators: PRO DEG"));
    CHECK_EQ(after("key mode"), std::string("indicators: RUN DEG"));
    CHECK_EQ(after("key shift mode"), std::string("indicators: RSV DEG"));
    CHECK_EQ(after("key mode"), std::string("indicators: RUN DEG"));
    CHECK_EQ(after("key pro"), std::string("indicators: PRO DEG"));
    CHECK_EQ(after("key shift mode"), std::string("indicators: RSV DEG"));
}

// The PC-1350 asks nothing: RUN mode, BASIC from the start of
// the RAM + 30 [6F01]. MEM is what Sharp's manual gives for 4, 12 and 20 KB.
TEST(pc1350_finds_its_memory) {
    Booted b(c1403::kPc1350);
    SKIP_UNLESS(b.build(), c1403::test::kNoPc1350Roms);
    auto& board = static_cast<c1403::Pc140xMachine&>(*b.machine).board();
    struct Memory {
        std::size_t card;
        int basic;
        const char* mem;
    };
    for (const Memory& m : {Memory{0, 0x6030, " 3070."}, Memory{0x2000, 0x4030, " 11262."}, Memory{0x4000, 0x2030, " 19454."}}) {
        if (m.card) CHECK(board.cardSlots()->setCard(0, std::vector<std::uint8_t>(m.card, 0)));
        else board.cardSlots()->takeCard(0);
        b.machine->coldBoot();
        CHECK(b.runUntil("RUN MODE\n>", 3.0));
        CHECK_EQ(b.lit(), std::string("RUN"));
        CHECK_EQ(b.peek(0x6F01) | b.peek(0x6F02) << 8, m.basic);
        CHECK_EQ(b.peek(0x6F16) & 0x80, 0);   // the export model
        b.type({"m", "e", "m", "enter"});
        CHECK(b.runUntil(m.mem, 2.0));
    }
}

// DEGREE from the first start on, with and without a card and after a cold
// boot; the unit chosen stays through the POWER switch.
TEST(pc1350_starts_in_degrees) {
    for (const bool card : {true, false}) {
        Booted b(c1403::kPc1350);
        SKIP_UNLESS(b.build(), c1403::test::kNoPc1350Roms);
        if (!card) static_cast<c1403::Pc140xMachine&>(*b.machine).board().cardSlots()->takeCard(0);
        const auto sine = [&] { b.type({"cls", "s", "i", "n", "3", "0", "enter"}); };
        CHECK(b.runUntil("RUN MODE\n>", 3.0));
        sine();
        CHECK(b.runUntil(" 0.5", 2.0));
        b.machine->coldBoot();
        CHECK(b.runUntil("RUN MODE\n>", 3.0));
        sine();
        CHECK(b.runUntil(" 0.5", 2.0));
        b.type({"cls", "r", "a", "d", "i", "a", "n", "enter"});
        b.machine->advance(b.machine->descriptor().tickRate);
        b.power(false);
        b.machine->advance(b.machine->descriptor().tickRate);
        b.power(true);
        CHECK(b.runUntil("RUN MODE\n>", 3.0));
        sine();
        CHECK(b.runUntil("-9.880316241E-01", 2.0));
    }
}

// Every key gives the byte its ROM's key table has for the code of its scan
// ([ROM:pc1350/cpu-1350.rom@0436], A at its RTN; [ROM:pc1350/bas-1350.rom@8403]).
TEST(pc1350_every_key_gives_its_code) {
    Booted b(c1403::kPc1350);
    SKIP_UNLESS(b.build(), c1403::test::kNoPc1350Roms);
    b.machine->coldBoot();
    CHECK(b.runUntil("RUN MODE\n>", 3.0));
    struct Code {
        const char* key;
        int value;
    };
    std::vector<Code> codes = {{"shift", 0x10}, {"def", 0x12},  {"sml", 0x15},  {"cls", 0x02},  {"mode", 0x08},
                               {"up", 0x04},    {"down", 0x05}, {"right", 0x0E}, {"left", 0x0F}, {"enter", 0x0D},
                               {"ins", 0x0B},   {"del", 0x0C},  {"brk", 0x07},  {"spc", ' '},   {"plus", '+'},
                               {"minus", '-'},  {"mul", '*'},   {"div", '/'},   {"dot", '.'},   {"eq", '='},
                               {"comma", ','},  {"semicolon", ';'}, {"colon", ':'}, {"lpar", '('}, {"rpar", ')'}};
    static const char kPlain[] = "0123456789abcdefghijklmnopqrstuvwxyz";
    std::vector<std::string> names;
    for (const char* p = kPlain; *p; ++p) names.emplace_back(1, *p);
    for (const std::string& n : names) codes.push_back({n.c_str(), n[0] >= 'a' ? n[0] - 0x20 : n[0]});
    CHECK_EQ(codes.size(), c1403::Sc61860Keyboard::names(c1403::Sc61860Keyboard::pc1350()).size());
    const auto& cpu = static_cast<c1403::Pc140xMachine&>(*b.machine).board().cpu();
    const auto step = [&] { b.machine->advance(1); };
    for (const Code& c : codes) {
        b.waitReady();
        b.machine->keyDown(KeyId{c.key});
        for (int i = 0; i < 100000 && cpu.pc() != 0x0436; ++i) step();
        for (int i = 0; i < 100000 && cpu.pc() != 0x0498; ++i) step();
        const int code = cpu.ram(c1403::Sc61860::kA);
        const int value = code <= 0x40 ? b.peek(static_cast<std::uint16_t>(0x8403 + code)) : -1;
        if (value != c.value) std::fprintf(stderr, "  key %s\n", c.key);
        CHECK_EQ(value, c.value);
        b.machine->advance(b.machine->descriptor().tickRate / 20);
        b.machine->keyUp(KeyId{c.key});
        b.machine->advance(b.machine->descriptor().tickRate / 10);
    }
}

// The program stays through Reset, through the POWER switch with and without
// a card, and goes with its card into another machine.
TEST(pc1350_keeps_its_program) {
    for (const bool card : {true, false}) {
        Booted b(c1403::kPc1350);
        SKIP_UNLESS(b.build(), c1403::test::kNoPc1350Roms);
        auto& pc = static_cast<c1403::Pc140xMachine&>(*b.machine);
        if (!card) pc.board().cardSlots()->takeCard(0);
        const auto lists = [](Booted& m) {
            m.type({"mode", "l", "i", "s", "t", "enter"});
            return m.runUntil("10:PRINT 7*6", 2.0);
        };
        b.machine->coldBoot();
        CHECK(b.runUntil("RUN MODE\n>", 3.0));
        b.type({"mode", "1", "0", "p", "r", "i", "n", "t", "spc", "7", "mul", "6", "enter"});
        b.machine->advance(b.machine->descriptor().tickRate);
        b.machine->reset();
        CHECK(b.runUntil("RUN MODE\n>", 3.0));
        CHECK(lists(b));
        b.power(false);
        b.machine->advance(b.machine->descriptor().tickRate);
        CHECK(pc.board().cpu().off());
        CHECK(!b.machine->readDisplay().on);
        b.power(true);
        CHECK(b.runUntil("RUN MODE\n>", 3.0));
        CHECK(lists(b));
        if (!card) continue;
        std::vector<std::uint8_t> taken = pc.board().cardSlots()->cardSwitchedOff(0);
        Booted other(c1403::kPc1350);
        CHECK(other.build());
        CHECK(static_cast<c1403::Pc140xMachine&>(*other.machine).board().cardSlots()->setCard(0, std::move(taken)));
        other.machine->powerCycle();
        CHECK(other.runUntil("RUN MODE\n>", 3.0));
        CHECK(lists(other));
    }
}

// The PC-1350J, the same ROM without the export model's jumper: SML lights
// KANA, the letters give katakana, SHIFT * the yen sign; it stays so through
// the POWER switch. The PC-1350 has small letters. With both ROM versions.
TEST(pc1350j_is_the_japanese_machine) {
    for (const bool japanese : {true, false})
        for (const char* version : {"1", "0"}) {
            Booted b(japanese ? c1403::kPc1350J : c1403::kPc1350, VariantId{version});
            SKIP_UNLESS(b.build(), c1403::test::kNoPc1350Roms);
            b.machine->coldBoot();
            CHECK(b.runUntil("RUN MODE\n>", 3.0));
            b.power(false);
            b.machine->advance(b.machine->descriptor().tickRate);
            b.power(true);
            CHECK(b.runUntil("RUN MODE\n>", 3.0));
            CHECK_EQ(b.peek(0x6F16) & 0x80, japanese ? 0x80 : 0);
            b.type({"sml", "a", "shift", "mul"});
            CHECK(b.runUntil(japanese ? "ﾀ¥" : "a", 1.0));
            CHECK_EQ(b.lit(), std::string(japanese ? "RUN KANA" : "RUN SML"));
        }
}
