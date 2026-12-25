// The SC61860 debug target (core/Debug/Sc61860Debugging) on a PC-1403H with
// made-up ROMs, through machine::Debugging only: registers, peek and poke
// (banked too), breakpoints with and without a bank, watches on memory and
// internal RAM, the observer and retired(), decoding, the call depth and the
// history. Through the harness on the real ROM: step over and out of a far
// call between the banks.

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "HarnessRun1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/Pc140xMachine.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "machine/Conformance.hpp"

using namespace calcu::machine;

namespace {

constexpr std::size_t kMemory = 0, kIram = 1;
constexpr std::uint16_t kCode = 0x8000;

// The CPU ROM starts with 12; ROM bank n holds 20+n in every cell but its
// first, which is RTN (37).
struct Rig {
    std::vector<std::uint8_t> cpuRom = std::vector<std::uint8_t>(0x2000, 0x00);
    std::array<std::vector<std::uint8_t>, 4> banks;
    std::unique_ptr<c1403::Pc140xMachine> machine;
    Debugging* d = nullptr;
    DebugTarget* t = nullptr;

    explicit Rig(const std::vector<std::uint8_t>& code = {}) {
        cpuRom[0] = 0x12;
        for (std::size_t b = 0; b < banks.size(); ++b) {
            banks[b].assign(0x4000, static_cast<std::uint8_t>(0x20 + b));
            banks[b][0] = 0x37;
        }
        const MachineDescriptor& desc = *c1403::catalogue().model(ModelId{c1403::kPc1403H});
        const c1403::Model1403& model = *c1403::modelOf(c1403::kPc1403H);
        const std::span<const std::uint8_t> roms[] = {cpuRom, banks[0], banks[1], banks[2], banks[3]};
        machine = std::make_unique<c1403::Pc140xMachine>(desc, std::nullopt, c1403::buildBoard(model, roms), model);
        d = machine->debugging();
        t = &d->target(0);
        for (std::size_t i = 0; i < code.size(); ++i) t->poke(kMemory, kCode + i, code[i], {});
        set("PC", kCode);
        set("R", 0x5C);
    }
    std::size_t reg(const char* name) const {
        const auto& r = t->info().registers;
        for (std::size_t i = 0; i < r.size(); ++i)
            if (r[i].name == name) return i;
        return r.size();
    }
    std::uint64_t get(const char* name) const { return t->readRegister(reg(name)); }
    bool set(const char* name, std::uint64_t v) { return t->writeRegister(reg(name), v); }
    std::uint64_t cell(std::size_t space, std::uint64_t a, BankSelect b = {}) const { return t->peek(space, a, b).value; }
    // Advances with the checks; the stop, if one came.
    std::optional<DebugStop> run(Checks c, Ticks ticks = 2000) {
        d->setChecks(c);
        machine->advance(ticks);
        d->setChecks({});
        return d->takeStop();
    }
};

// Stops after `count` instructions, keeping the addresses it saw.
struct CountingObserver final : InstructionObserver {
    std::size_t count = 0;
    std::vector<std::uint64_t> seen;
    bool stopAfter(const InstructionEvent& ev) override {
        seen.push_back(ev.address);
        return seen.size() == count;
    }
};

} // namespace

TEST(sc61860_target_is_listed_and_conforms) {
    Rig r;
    CHECK_EQ(r.d->targetCount(), std::size_t{1});
    const TargetInfo& info = r.t->info();
    CHECK_EQ(info.name.value, std::string("SC61860"));
    CHECK_EQ(info.registers.size(), std::size_t{17});
    CHECK_EQ(info.spaces.size(), std::size_t{2});
    CHECK_EQ(info.spaces[kMemory].size, std::uint64_t{0x10000});
    CHECK_EQ(info.spaces[kMemory].banked.size(), std::size_t{1});
    CHECK_EQ(info.spaces[kMemory].banked[0].first, std::uint64_t{0x4000});
    CHECK_EQ(info.spaces[kMemory].banked[0].banks, 4u);
    CHECK_EQ(info.spaces[kMemory].banked[0].firstBank, 0x08u);   // the latch values, as the qualifier
    CHECK_EQ(info.spaces[kIram].size, std::uint64_t{96});
    CHECK(info.offers.watches);
    CHECK_EQ(info.offers.qualifier.size(), std::size_t{1});
    CHECK_EQ(info.offers.qualifier[0].values, (std::vector<std::string>{"0x08", "0x09", "0x0a", "0x0b"}));
    CHECK(checkDebugging(*r.machine).empty());
}

TEST(sc61860_registers_read_and_write) {
    Rig r;
    CHECK(r.set("A", 0x5A));
    CHECK_EQ(r.cell(kIram, 0x02), std::uint64_t{0x5A});
    CHECK(r.set("X", 0x1234));
    CHECK_EQ(r.cell(kIram, 0x04), std::uint64_t{0x34});
    CHECK_EQ(r.cell(kIram, 0x05), std::uint64_t{0x12});
    CHECK_EQ(r.get("X"), std::uint64_t{0x1234});
    CHECK(r.set("N", 0x77));
    CHECK_EQ(r.cell(kIram, 0x0B), std::uint64_t{0x77});
    CHECK(r.set("P", 0x7F));
    CHECK(!r.set("P", 0x80));   // 7 bits
    CHECK_EQ(r.get("P"), std::uint64_t{0x7F});
    CHECK(r.set("DP", 0xBEEF));
    CHECK_EQ(r.get("DP"), std::uint64_t{0xBEEF});
    CHECK(r.set("C", 1));
    CHECK(!r.set("Z", 2));
    CHECK_EQ(r.get("C"), std::uint64_t{1});
    CHECK_EQ(r.get("Z"), std::uint64_t{0});
    CHECK_EQ(r.get("PC"), std::uint64_t{kCode});
    CHECK_EQ(r.t->nextAddress(), std::uint64_t{kCode});
}

TEST(sc61860_peek_and_poke_memory_and_iram) {
    Rig r;
    CHECK_EQ(r.cell(kMemory, 0x0000), std::uint64_t{0x12});   // the mask ROM, as the code sees it
    CHECK_EQ(r.cell(kMemory, 0x4001), std::uint64_t{0x20});   // latch 08 after a cold start
    // A banked peek reads that bank (by its latch value) and leaves the latch alone.
    CHECK_EQ(r.cell(kMemory, 0x4001, BankSelect{0x0A, std::nullopt}), std::uint64_t{0x22});
    CHECK_EQ(r.cell(kMemory, 0x7FFF, BankSelect{0x0B, std::nullopt}), std::uint64_t{0x23});
    CHECK_EQ(r.cell(kMemory, 0x4001, BankSelect{0x08, std::nullopt}), std::uint64_t{0x20});
    CHECK_EQ(r.t->qualifierNow(), std::vector<std::string>{"0x08"});
    CHECK_EQ(r.cell(kMemory, 0x4001), std::uint64_t{0x20});
    CHECK_EQ(r.t->peek(kMemory, 0x4001, BankSelect{0x0C, std::nullopt}).kind, CellRead::Unreadable);
    CHECK_EQ(r.t->peek(kMemory, 0x4001, BankSelect{2, std::nullopt}).kind, CellRead::Unreadable);
    // RAM takes a poke; the ROMs and the open bus refuse it.
    CHECK(r.t->poke(kMemory, 0x9000, 0xA5, {}));
    CHECK_EQ(r.cell(kMemory, 0x9000), std::uint64_t{0xA5});
    CHECK(!r.t->poke(kMemory, 0x0100, 0x00, {}));
    CHECK(!r.t->poke(kMemory, 0x4001, 0x00, {}));
    CHECK(!r.t->poke(kMemory, 0x2000, 0x00, {}));
    CHECK(!r.t->poke(kMemory, 0x9000, 0x100, {}));
    // A poke into the bank latch is the CPU's write: it switches the bank.
    CHECK(r.t->poke(kMemory, 0x3C00, 0x0B, {}));
    CHECK_EQ(r.t->qualifierNow(), std::vector<std::string>{"0x0b"});
    CHECK_EQ(r.cell(kMemory, 0x4001), std::uint64_t{0x23});
    // bankAt: the latch value inside 4000-7FFF of memory only.
    CHECK_EQ(r.t->bankAt(kMemory, 0x4000).value_or(0), 0x0Bu);
    CHECK_EQ(r.t->bankAt(kMemory, 0x7FFF).value_or(0), 0x0Bu);
    CHECK(!r.t->bankAt(kMemory, 0x3FFF).has_value());
    CHECK(!r.t->bankAt(kMemory, 0x8000).has_value());
    CHECK(!r.t->bankAt(kIram, 0x40).has_value());
    // Internal RAM: 96 cells.
    CHECK(r.t->poke(kIram, 0x5F, 0x42, {}));
    CHECK_EQ(r.cell(kIram, 0x5F), std::uint64_t{0x42});
    CHECK_EQ(r.t->peek(kIram, 96, {}).kind, CellRead::Unreadable);
    CHECK(!r.t->poke(kIram, 96, 0, {}));
}

// LIDP 3C00; LIA 09; STD; CALL 4000; LIA 0A; STD; CALL 4000; JP 800F:
// 4000 (RTN) is reached in bank 09, then in bank 0A.
TEST(sc61860_breakpoints_with_and_without_a_bank) {
    Rig r({0x10, 0x3C, 0x00, 0x02, 0x09, 0x52, 0x78, 0x40, 0x00, 0x02, 0x0A, 0x52, 0x78, 0x40, 0x00, 0x79, 0x80, 0x0F});
    // No check: no stop.
    r.t->setBreakpoints({0x4000});
    CHECK(!r.run({}, 200).has_value());
    // Again from the start, with the check.
    r.set("PC", kCode);
    r.set("R", 0x5C);
    auto s = r.run(Checks{true, false, nullptr});
    CHECK(s.has_value() && s->kind == DebugStop::Breakpoint && s->address == 0x4000);
    CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x4000});   // before the instruction
    CHECK_EQ(r.t->qualifierNow(), std::vector<std::string>{"0x09"});
    CHECK(r.t->qualifierMatches({""}, 0x4000));
    CHECK(!r.t->qualifierMatches({"0x0a"}, 0x4000));
    CHECK(r.t->qualifierMatches({"0x09"}, 0x4000));
    CHECK(!r.t->qualifierMatches({"0x09"}, 0x8000));   // no bank outside 4000-7FFF
    // Standing at it again stops at once; passed once, the next stop is in bank 0A.
    s = r.run(Checks{true, false, nullptr});
    CHECK(s.has_value() && s->kind == DebugStop::Breakpoint && s->address == 0x4000);
    const std::uint64_t retired = r.t->retired();
    r.d->passOnce(0);
    s = r.run(Checks{true, false, nullptr});
    CHECK(s.has_value() && s->kind == DebugStop::Breakpoint && s->address == 0x4000);
    CHECK_EQ(r.t->retired(), retired + 4);   // RTN, LIA, STD, CALL
    CHECK(r.t->qualifierMatches({"0x0a"}, 0x4000));
    // Taken off: the program runs on in its loop.
    r.t->setBreakpoints({});
    r.d->passOnce(0);
    CHECK(!r.run(Checks{true, false, nullptr}).has_value());
    CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x800F});
}

// LIDP 9000; LIA 55; STD; LDD; LP 05; LDM; JP 8009.
TEST(sc61860_watches_on_memory_and_iram) {
    const std::vector<std::uint8_t> code{0x10, 0x90, 0x00, 0x02, 0x55, 0x52, 0x57, 0x85, 0x59, 0x79, 0x80, 0x09};
    const Checks watches{false, true, nullptr};
    {   // A write to memory stops after the instruction that wrote.
        Rig r(code);
        r.t->setWatches({WatchRange{kMemory, 0x9000, 1, false, true}});
        auto s = r.run(watches);
        CHECK(s.has_value() && s->kind == DebugStop::Watch);
        CHECK_EQ(s->hits.size(), std::size_t{1});
        CHECK(s->hits[0].space == kMemory && s->hits[0].address == 0x9000 && s->hits[0].write);
        CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x8006});
        CHECK_EQ(r.cell(kMemory, 0x9000), std::uint64_t{0x55});
        r.d->passOnce(0);
        CHECK(!r.run(watches).has_value());   // no write again
    }
    {   // A read of memory; the fetches of the code are no access.
        Rig r(code);
        r.t->setWatches({WatchRange{kMemory, 0x9000, 1, true, false}, WatchRange{kMemory, kCode, 12, true, true}});
        auto s = r.run(watches);
        CHECK(s.has_value() && s->kind == DebugStop::Watch && s->hits.size() == 1);
        CHECK(s->hits[0].address == 0x9000 && !s->hits[0].write);
        CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x8007});
    }
    {   // Internal RAM: A (02) written by LIA and LDD; LDM reads (P) and writes A.
        Rig r(code);
        r.t->setWatches({WatchRange{kIram, 0x05, 1, true, false}, WatchRange{kIram, 0x02, 1, false, true}});
        auto s = r.run(watches);
        CHECK(s.has_value() && s->kind == DebugStop::Watch && s->hits.size() == 1);
        CHECK(s->hits[0].space == kIram && s->hits[0].address == 0x02 && s->hits[0].write);
        CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x8005});
        r.d->passOnce(0);
        s = r.run(watches);   // STD only reads A
        CHECK(s.has_value() && s->hits.size() == 1 && s->hits[0].write);
        CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x8007});
        r.d->passOnce(0);
        s = r.run(watches);
        CHECK(s.has_value() && s->hits.size() == 2);
        CHECK(s->hits[0].space == kIram && s->hits[0].address == 0x05 && !s->hits[0].write);
        CHECK(s->hits[1].space == kIram && s->hits[1].address == 0x02 && s->hits[1].write);
        CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x8009});
    }
    {   // Watches without the check: no stop.
        Rig r(code);
        r.t->setWatches({WatchRange{kMemory, 0x9000, 1, true, true}});
        CHECK(!r.run({}).has_value());
    }
}

TEST(sc61860_observer_sees_each_instruction) {
    Rig r({0x02, 0x01, 0x02, 0x02, 0x02, 0x03, 0x79, 0x80, 0x00});   // LIA 1; LIA 2; LIA 3; JP 8000
    CountingObserver o;
    o.count = 5;
    const std::uint64_t before = r.t->retired();
    auto s = r.run(Checks{false, false, &o});
    CHECK(s.has_value() && s->kind == DebugStop::Observer);
    CHECK_EQ(o.seen, (std::vector<std::uint64_t>{0x8000, 0x8002, 0x8004, 0x8006, 0x8000}));
    CHECK_EQ(s->address, std::uint64_t{0x8002});
    CHECK_EQ(r.t->retired(), before + 5);
}

// The program above: each instruction's event carries the bank it ran in,
// the RTN at 4000 bank 09 and then 0A; outside 4000-7FFF none, the STD that
// switches the bank too.
TEST(sc61860_event_carries_the_bank_it_ran_in) {
    Rig r({0x10, 0x3C, 0x00, 0x02, 0x09, 0x52, 0x78, 0x40, 0x00, 0x02, 0x0A, 0x52, 0x78, 0x40, 0x00, 0x79, 0x80, 0x0F});
    struct Banks final : InstructionObserver {
        std::vector<std::pair<std::uint64_t, std::optional<std::uint32_t>>> seen;
        bool stopAfter(const InstructionEvent& ev) override {
            seen.emplace_back(ev.address, ev.bank);
            return seen.size() == 8;
        }
    } o;
    auto s = r.run(Checks{false, false, &o});
    CHECK(s.has_value() && s->kind == DebugStop::Observer);
    CHECK_EQ(o.seen.size(), std::size_t{8});
    if (o.seen.size() != 8) return;
    // LIDP, LIA, STD, CALL, RTN (4000), LIA, STD, CALL
    CHECK(o.seen[4].first == 0x4000 && o.seen[4].second == 0x09u);
    for (std::size_t i : {0u, 1u, 2u, 3u, 5u, 6u, 7u}) CHECK(!o.seen[i].second.has_value());
    struct One final : InstructionObserver {
        std::optional<std::uint32_t> bank;
        bool stopAfter(const InstructionEvent& ev) override {
            bank = ev.bank;
            return true;
        }
    } one;
    s = r.run(Checks{false, false, &one});
    CHECK_EQ(one.bank.value_or(0), 0x0Au);   // the RTN at 4000 in bank 0A
}

// CALL 8010; NOPW; ... 8010: LIA 05; RTN. Decoded in cuasm syntax,
// through a name where one is given; the flow of each instruction.
TEST(sc61860_decodes_and_tells_calls_from_returns) {
    std::vector<std::uint8_t> code(0x13, 0x4D);
    const std::uint8_t call[] = {0x78, 0x80, 0x10}, sub[] = {0x02, 0x05, 0x37};
    std::copy(std::begin(call), std::end(call), code.begin());
    std::copy(std::begin(sub), std::end(sub), code.begin() + 0x10);
    Rig r(code);
    const TargetOffers& offers = r.t->info().offers;
    CHECK(offers.decode && offers.stepOverOut);
    CHECK_EQ(offers.history, std::size_t{32});
    auto d = r.t->decode(kCode);
    CHECK(d.has_value() && d->text == "call 0x8010" && d->cells == 3u);
    DecodeInput named;
    named.name = [](std::uint64_t a) { return a == 0x8010 ? std::string("SUB") : std::string(); };
    d = r.t->decodeWith(kCode, named);
    CHECK(d.has_value() && d->text == "call SUB");
    d = r.t->decode(0x8010);
    CHECK(d.has_value() && d->text == "lia 0x05" && d->cells == 2u);
    d = r.t->decode(0x0000);   // the mask ROM: 12 00, lip 0x00
    CHECK(d.has_value() && d->text == "lip 0x00");
    const std::vector<std::uint64_t> cells{0xE0, 0x10};   // cells given: cal 0x0010
    d = r.t->decodeWith(0x9000, DecodeInput{&cells, {}});
    CHECK(d.has_value() && d->text == "cal 0x0010" && d->cells == 2u);
    CHECK(!r.t->decode(0x10000).has_value());
    CHECK_EQ(r.t->flowAt(kCode), Flow::Call);
    CHECK_EQ(r.t->flowAt(0x8012), Flow::Return);
    CHECK_EQ(r.t->flowAt(0x8003), Flow::Other);
}

// The call depth grows with CALL and PTC and falls with RTN, counted
// while the checks are on; the history keeps those instructions, newest
// first, with the registers before each and its cells.
// 8000 CALL 8010; 8003 PTC 1,800E; 8007 DTC (05: 8010, default 8010);
// 8010 LIA 05; RTN.
TEST(sc61860_call_depth_and_history) {
    std::vector<std::uint8_t> code(0x13, 0x4D);
    const std::uint8_t prog[] = {0x78, 0x80, 0x10, 0x7A, 0x01, 0x80, 0x0E, 0x69, 0x05, 0x80, 0x10, 0x80, 0x10};
    std::copy(std::begin(prog), std::end(prog), code.begin());
    code[0x10] = 0x02;
    code[0x11] = 0x05;
    code[0x12] = 0x37;
    Rig r(code);
    CHECK(r.t->history(5).empty());
    const std::uint64_t depth0 = r.t->callDepth();
    CountingObserver o;
    auto steps = [&](std::size_t n) {
        o.seen.clear();
        o.count = n;
        r.run(Checks{false, false, &o});
    };
    steps(1);   // CALL
    CHECK_EQ(r.t->callDepth(), depth0 + 1);
    CHECK_EQ(r.get("R"), std::uint64_t{0x5A});
    steps(2);   // LIA, RTN
    CHECK_EQ(r.t->callDepth(), depth0);
    CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x8003});
    steps(2);   // PTC, DTC into 8010 with the return address 800E
    CHECK_EQ(r.t->callDepth(), depth0 + 1);
    CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x8010});
    steps(2);   // LIA, RTN to 800E
    CHECK_EQ(r.t->callDepth(), depth0);
    CHECK_EQ(r.t->nextAddress(), std::uint64_t{0x800E});

    const std::vector<HistoryEntry> h = r.t->history(100);
    CHECK_EQ(h.size(), std::size_t{7});
    if (h.size() != 7) return;
    std::vector<std::uint64_t> at;
    for (const HistoryEntry& e : h) at.push_back(e.address);
    CHECK_EQ(at, (std::vector<std::uint64_t>{0x8012, 0x8010, 0x8007, 0x8003, 0x8012, 0x8010, 0x8000}));
    const HistoryEntry& call = h.back();
    CHECK_EQ(call.code, (std::vector<std::uint64_t>{0x78, 0x80, 0x10}));
    CHECK(call.text == "call 0x8010");
    CHECK_EQ(call.registers.size(), r.t->info().registers.size());
    CHECK_EQ(call.registers[r.reg("R")], std::uint64_t{0x5C});   // before the call
    CHECK_EQ(call.registers[r.reg("PC")], std::uint64_t{0x8000});
    CHECK_EQ(h[5].registers[r.reg("R")], std::uint64_t{0x5A});   // LIA inside the routine
    CHECK_EQ(h[4].registers[r.reg("A")], std::uint64_t{0x05});   // RTN, after LIA 05
    CHECK(h[3].text == "ptc 1, 0x800E" && h[3].code.size() == 4);
    CHECK(h[2].text == "dtc" && h[2].code == std::vector<std::uint64_t>{0x69});   // its table not kept
    auto d = r.t->decodeWith(call.address, DecodeInput{&call.code, {}});
    CHECK(d.has_value() && d->text == "call 0x8010");
    const std::vector<HistoryEntry> two = r.t->history(2);
    CHECK_EQ(two.size(), std::size_t{2});
    CHECK(!two.empty() && two[0].address == 0x8012);

    // Without the checks: neither counted nor kept.
    r.set("PC", kCode);
    r.machine->advance(10);
    CHECK_EQ(r.t->callDepth(), depth0);
    CHECK_EQ(r.t->history(100).size(), std::size_t{7});
}

// On the real ROM: a step over a CALL of the far call (1D58: J = 06, then
// bank 09's vector 4006, the display of internal RAM 10-27) ends after the
// CALL, in the caller's bank, though the far call takes the return address
// off the R stack onto its bank stack (FF72) on the way. A step out of the
// routine in bank 09 ends in the far call (1DC3), the next one at the caller.
TEST(sc61860_steps_over_and_out_of_a_far_call_on_the_rom) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    c1403::test::Run r;
    if (!c1403::test::ready(r, c1403::kPc1403H)) return;
    CHECK(c1403::test::has(r.line("pause"), "paused"));
    // C000 CALL 1D58; C003 NOPW
    CHECK(r.done("poke SC61860 memory 0xc000 0x78 0x1d 0x58 0x4d"));
    CHECK(r.done("set-register SC61860 PC 0xc000"));
    const std::string disassembly = r.line("disassemble SC61860 0xc000 2");
    CHECK(c1403::test::has(disassembly, "call 0x1D58"));
    CHECK(c1403::test::has(disassembly, "nopw"));
    CHECK(c1403::test::has(r.line("targets"), "offers: watches step-over-out decode access-marks history 32"));
    const std::string before = r.line("registers SC61860");
    CHECK(c1403::test::has(r.line("step-over"), "paused"));
    std::string after = r.line("registers SC61860");
    CHECK(c1403::test::has(after, "PC = 0xc003"));
    auto field = [](const std::string& regs, const std::string& name) {
        const auto at = regs.find("\n" + name + " = ");
        return at == std::string::npos ? std::string() : regs.substr(at + 1, regs.find('\n', at + 1) - at - 1);
    };
    CHECK_EQ(field(after, "R"), field(before, "R"));
    CHECK(c1403::test::has(r.line("history SC61860 1"), "rtn"));   // the far call's own, at 1DEC
    CHECK(c1403::test::has(r.line("history SC61860 1"), "0x1dec"));

    // Into the routine in bank 09, then out twice.
    CHECK(r.done("set-register SC61860 PC 0xc000"));
    CHECK(c1403::test::has(r.line("break SC61860 0x4006 bank=0x09"), "breakpoint"));
    CHECK(c1403::test::has(r.line("resume"), "running"));
    CHECK(c1403::test::has(r.line("wait 1s"), "reason breakpoint"));
    CHECK(c1403::test::has(r.line("registers SC61860"), "PC = 0x4006"));
    CHECK(c1403::test::has(r.line("history SC61860 1"), "jp 0x4006"));   // the jump the far call built at FF8C
    CHECK(r.done("break off"));
    CHECK(c1403::test::has(r.line("step-out"), "paused"));
    CHECK(c1403::test::has(r.line("registers SC61860"), "PC = 0x1dc3"));
    CHECK(c1403::test::has(r.line("step-out"), "paused"));
    after = r.line("registers SC61860");
    CHECK(c1403::test::has(after, "PC = 0xc003"));
    CHECK_EQ(field(after, "R"), field(before, "R"));
}

// The far-call code between banks, passed through by a step: the PC-1403's
// and the PC-1460's at the same addresses, the PC-1360's (in both ROM
// versions) and the PC-1475's at their own; none on the models without banks.
// Per bank the last cell of its stubs, the next one no longer.
TEST(sc61860_pass_through_is_the_roms_bank_switching) {
    struct Case {
        const char* model;
        const char* version;
        std::uint16_t bankRegister;
        std::uint8_t firstBank;
        std::vector<std::pair<std::uint16_t, std::uint16_t>> anyBank;   // first to last, whatever bank is in
        std::vector<std::uint16_t> stubsEnd;                            // of each bank
    };
    using Ranges = std::vector<std::pair<std::uint16_t, std::uint16_t>>;
    const Ranges fourBanks{{0x1D36, 0x1FCF}, {0xFF8C, 0xFF8E}};
    const Ranges pc1360{{0x1283, 0x12DA}, {0x1A04, 0x1A35}, {0x1E80, 0x1F75}, {0xFF0D, 0xFF0F}};
    const std::vector<std::uint16_t> pc1360Stubs{0x435D, 0x418A, 0x4143, 0x40CC, 0x414E, 0x4147, 0x4003, 0x4061};
    const Case cases[] = {
        {c1403::kPc1403H, "", 0x3C00, 0x08, fourBanks, {0x420B, 0x40FF, 0x40FF, 0x40FF}},
        {c1403::kPc1460, "", 0x3C00, 0x00, fourBanks, {0x420B, 0x40FF, 0x40FF, 0x40FF}},
        {c1403::kPc1360, "5", 0x3400, 0x00, pc1360, pc1360Stubs},
        {c1403::kPc1360, "2", 0x3400, 0x00, pc1360, pc1360Stubs},
        {c1403::kPc1475, "", 0x3400, 0x00,
         {{0x1380, 0x13D9}, {0x19D3, 0x19E2}, {0x1DFE, 0x1E6E}, {0x1E80, 0x1FDE}, {0xFD7D, 0xFD7F}},
         {0x434C, 0x4212, 0x418C, 0x40FA, 0x4196, 0x4245, 0x41D4, 0x4123}},
        {c1403::kPc1261, "", 0, 0, {}, {}},
        {c1403::kPc1350, "", 0, 0, {}, {}},
    };
    for (const Case& k : cases) {
        const std::optional<VariantId> version = *k.version ? std::optional(VariantId{k.version}) : std::nullopt;
        const auto machine = c1403::test::buildMachine(c1403::test::roms(), k.model, nullptr, 0, version);
        if (!machine) {
            testharness::skip(c1403::test::noRoms(k.model));
            continue;
        }
        const int failed = testharness::failCount();
        const DebugTarget& t = machine->debugging()->target(0);
        auto& board = static_cast<c1403::Pc140xMachine&>(*machine).board();
        for (const auto& [first, last] : k.anyBank) {
            CHECK(!t.passThrough(first - 1u));
            CHECK(t.passThrough(first));
            CHECK(t.passThrough(last));
            CHECK(!t.passThrough(last + 1u));
        }
        for (std::size_t b = 0; b < k.stubsEnd.size(); ++b) {
            board.write(k.bankRegister, static_cast<std::uint8_t>(k.firstBank + b));
            CHECK(t.passThrough(0x4000));
            CHECK(t.passThrough(k.stubsEnd[b]));
            CHECK(!t.passThrough(k.stubsEnd[b] + 1u));
        }
        if (k.stubsEnd.empty())
            for (std::uint32_t a = 0; a <= 0xFFFF; ++a)
                if (t.passThrough(a)) {
                    CHECK(!t.passThrough(a));
                    break;
                }
        if (testharness::failCount() != failed) std::fprintf(stderr, "  on the %s %s\n", k.model, k.version);
    }
}

// The harness's `asm`, the Debug Console's mini-assembler on the bus owner
// (docs/DAP.md, Debug Console commands): only while paused; a line written
// at once and printed; a block, a line per `asm <line>` up to `asm .`, its
// labels then symbols; ROM refused; undo.
TEST(sc61860_harness_asm_writes_blocks_and_undoes) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    c1403::test::Run r;
    if (!c1403::test::ready(r, c1403::kPc1403H)) return;
    CHECK(c1403::test::has(r.line("asm 0xc000 nopw"), "running"));
    CHECK(c1403::test::has(r.line("pause"), "paused"));
    const std::string one = r.line("asm 0xc000 call 0x1D58; nopw");
    CHECK(c1403::test::has(one, "C000  78 1D 58"));
    CHECK(c1403::test::has(one, "C003  4D"));
    CHECK(c1403::test::has(r.line("peek SC61860 memory 0xc003"), "0xc003: 0x4d"));
    CHECK(c1403::test::has(r.line("asm 0xc010"), "Assembling at C010"));
    CHECK(c1403::test::has(r.line("asm lp: inca"), "C010  lp:"));
    CHECK(c1403::test::has(r.line("asm rtn"), "C011  37"));
    CHECK(c1403::test::has(r.line("asm ."), "End of the block at C012"));
    CHECK(c1403::test::has(r.line("asm 0xc020 call lp"), "78 C0 10"));
    CHECK(c1403::test::has(r.line("asm 0x0010 nopw"), "can't be written"));
    CHECK(c1403::test::has(r.line("asm undo"), "Undone: C020-C022"));
    CHECK(c1403::test::has(r.line("asm undo all"), "Undone: C000-C003"));
    CHECK(c1403::test::has(r.line("asm undo"), "Nothing to undo"));
}
