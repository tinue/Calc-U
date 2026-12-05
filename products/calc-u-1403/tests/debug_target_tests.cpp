// The SC61860 debug target (core/Debug/Sc61860Debugging) on a PC-1403H with
// made-up ROMs, through machine::Debugging only: registers, peek and poke
// (banked too), breakpoints with and without a bank, watches on memory and
// internal RAM, the observer and retired().

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "Machine/Catalogue1403.hpp"
#include "Machine/Pc140xMachine.hpp"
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
        auto board = std::make_unique<c1403::Board1403>(0x8000);
        board->loadRoms(cpuRom, {banks[0], banks[1], banks[2], banks[3]});
        machine = std::make_unique<c1403::Pc140xMachine>(
            desc, std::move(board), 0x8000, c1403::Pc140xMachine::RomFacts{0x0E68, 0x0EC6, c1403::kTraceModelPc1403H});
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
