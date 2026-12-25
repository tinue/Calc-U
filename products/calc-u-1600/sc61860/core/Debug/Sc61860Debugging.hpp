#pragma once
#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "CPU/Sc61860.hpp"
#include "Machine/ModelTables.hpp"
#include "machine/DebugTarget.hpp"

// The SC61860's debug target, SC61860, and the machine's Debugging with it
// (the only target):
//
//   registers  A B I J X Y K L M N P Q R DP PC C Z, before the instruction
//   spaces     memory: 64 K cells as the CPU addresses them, 0000-1FFF the
//              mask ROM, 4000-7FFF the ROM bank switched in (numbered by
//              their latch value: PC-1403 08-0B, PC-1360 00-07); iram: the
//              96 cells of internal RAM
//   code space memory
//   qualifier  bank: the bank latched (PC-1403 0x08-0x0b at 3C00, PC-1360
//              0x00-0x07 at 3400); a breakpoint with a
//              bank holds only inside 4000-7FFF
//
// A peek reads without an effect; with a bank it reads 4000-7FFF of that
// bank, the latch untouched. A poke is the CPU's write (into the latch it
// switches the bank); the ROMs and the open bus refuse it.
//
// It decodes in cuasm syntax (Debug/Sc61860Code) and steps over and out.
// The call depth counts the calls (CALL, CAL, PTC) less the returns (RTN)
// carried out while checking(), not the R stack: the ROM's far
// call between the PC-1403's banks moves its caller's return address off
// the R stack onto its own bank stack (FF72) and back (PC-1403-Ref
// PC-140x/PC-140x-ROM-Routines.md, far-call trampoline), so R alone would
// say a step over it had returned while it runs. The history keeps the last
// kHistory instructions carried out while checking().
//
// Sc61860Machine::advance asks stopBefore() and stopAfter() around each
// instruction while checking() and feeds each to feed() while it is set;
// with neither it runs its own path.
// Watches and the coverage's marks see the CPU's accesses through
// Sc61860Accesses, attached only while the checks have watches and a watch
// is set, or ask for accesses.

namespace c1403 {

class Sc61860Board;

class Sc61860Debugging final : public calcu::machine::Debugging,
                               public calcu::machine::DebugTarget,
                               private Sc61860Accesses {
public:
    static constexpr std::size_t kMemory = 0, kIram = 1;   // space indices
    static constexpr std::size_t kIramCells = 96;

    // `passes`: the ROM code that steps pass through (Model1403::passThrough).
    explicit Sc61860Debugging(Sc61860Board&, std::span<const CodeRange> passes = {});
    ~Sc61860Debugging();
    Sc61860Debugging(const Sc61860Debugging&) = delete;
    Sc61860Debugging& operator=(const Sc61860Debugging&) = delete;

    // ---- calcu::machine::Debugging ----
    std::size_t targetCount() const override { return 1; }
    calcu::machine::DebugTarget& target(std::size_t) override { return *this; }
    const calcu::machine::DebugTarget& target(std::size_t) const override { return *this; }
    std::size_t current() const override { return 0; }
    void setChecks(const calcu::machine::Checks&) override;
    std::optional<calcu::machine::DebugStop> takeStop() override;
    void passOnce(std::size_t target) override;
    bool setExecutionSink(calcu::machine::ExecutionSink* s) override {
        feed_.set(s);
        return true;
    }

    // ---- calcu::machine::DebugTarget ----
    const calcu::machine::TargetInfo& info() const override { return info_; }
    std::uint64_t nextAddress() const override;
    std::uint64_t readRegister(std::size_t) const override;
    bool writeRegister(std::size_t, std::uint64_t) override;
    calcu::machine::CellRead peek(std::size_t space, std::uint64_t address, calcu::machine::BankSelect) const override;
    bool poke(std::size_t space, std::uint64_t address, std::uint64_t value, calcu::machine::BankSelect) override;
    calcu::machine::CellKind cellKind(std::size_t space, std::uint64_t address, calcu::machine::BankSelect) const override;
    std::vector<std::string> qualifierNow() const override;
    bool qualifierMatches(const std::vector<std::string>& wanted, std::uint64_t address) const override;
    std::uint64_t retired() const override;
    void setBreakpoints(std::vector<std::uint64_t> addresses) override;
    bool setWatches(std::vector<calcu::machine::WatchRange>) override;
    // The latch value 08-0B inside 4000-7FFF of memory.
    std::optional<std::uint32_t> bankAt(std::size_t space, std::uint64_t address) const override;
    std::vector<calcu::machine::HistoryEntry> history(std::size_t count) const override;
    std::optional<calcu::machine::Decoded> decode(std::uint64_t address) const override;
    std::optional<calcu::machine::Decoded> decodeWith(std::uint64_t address,
                                                      const calcu::machine::DecodeInput&) const override;
    calcu::machine::Flow flowAt(std::uint64_t address) const override;
    std::uint64_t callDepth() const override { return depth_; }
    bool passThrough(std::uint64_t address) const override;

    static constexpr std::size_t kHistory = 32;

    // ---- Sc61860Machine::advance ----
    // Whether advance asks stopBefore() and stopAfter() around each instruction.
    bool checking() const { return checks_.breakpoints || checks_.watches || checks_.observer; }
    // Where Sc61860Machine::advance feeds each instruction carried out.
    calcu::machine::ExecutionFeed& feed() { return feed_; }
    // Before an instruction: true (the stop latched) at a breakpoint where
    // the CPU stands, unless passOnce() let it pass; else the instruction
    // goes into the history.
    bool stopBefore();
    // After the instruction that started at `address` and machine tick
    // `cycle` with `bank` (bankAt() before it ran) switched in there: true
    // (the stop latched) when it hit a watch or the observer said stop.
    bool stopAfter(std::uint16_t address, std::optional<std::uint32_t> bank, std::uint64_t cycle);

private:
    void access(Space, std::uint16_t address, bool write, std::uint8_t value) override;
    void arm();
    // The bank switched in, as its latch value 08-0B.
    std::uint8_t latchNow() const;
    std::string bankNow() const;
    // A code cell as the CPU fetches it now.
    std::uint8_t codeAt(std::uint16_t address) const;
    void record();

    // An instruction as it ran: the registers before it (the internal RAM
    // ones as cells 00-0B) and its cells (a dtc without its table).
    struct Ran {
        std::uint16_t pc = 0, dp = 0;
        std::array<std::uint8_t, 12> cells{};
        std::uint8_t p = 0, q = 0, r = 0;
        bool c = false, z = false;
        std::array<std::uint8_t, 4> code{};
        std::uint8_t length = 0;
    };

    Sc61860Board& board_;
    std::span<const CodeRange> passes_;
    bool banked_;   // the board has ROM banks at 4000-7FFF
    calcu::machine::TargetInfo info_;
    calcu::machine::Checks checks_;
    calcu::machine::ExecutionFeed feed_;
    std::bitset<0x10000> breakpoints_;
    std::optional<std::uint16_t> pass_;
    // Per space, the cells watched for reads and for writes.
    std::bitset<0x10000> watch_[2][2];   // [space][write]
    bool watched_ = false;
    std::vector<calcu::machine::WatchHit> hits_;   // of the instruction running
    std::optional<calcu::machine::DebugStop> stop_;
    std::array<Ran, kHistory> history_{};
    std::size_t newest_ = 0, kept_ = 0;
    // Calls less returns; far from 0, so that returns without their call
    // (a stack the ROM resets) never wrap it round.
    std::uint64_t depth_ = std::uint64_t{1} << 32;
};

} // namespace c1403
