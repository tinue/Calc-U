#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "debugger/Expression.hpp"
#include "debugger/SourceMap.hpp"
#include "machine/DebugTarget.hpp"

// The DAP's view of the machine's debug targets: threads, their
// registers by name with their flags, the bank state, memory, decoding and
// history, over the library's machine::Debugging alone.
//
// Threads are the debug targets in the machine's order, from 1. A thread
// id past the last names the last target, as the DAP's references always
// did. Addresses are 16 bits; a memory reference's second space is the one
// after the code space (the LH580x's ME1).

namespace calcu::dap {

struct Thread {
    int id = 0;
    std::string name;   // the target's label ("Z80 (SC7852)"), else its name
};

// A register as the Registers scope shows it.
struct Register {
    std::string name;   // as the target writes it ("PC")
    std::uint64_t value = 0;
    int bits = 8;
    std::vector<std::string> flags;   // a status register's flag names, least significant first
};

struct Decoded {
    std::string text;
    std::uint32_t len = 1;   // cells
};

class DapTargets {
public:
    // nullptr: no machine, or one without targets (every call is then empty).
    explicit DapTargets(calcu::machine::Debugging* debugging);

    bool valid() const { return m_debugging && m_debugging->targetCount() > 0; }
    calcu::machine::Debugging* debugging() const { return m_debugging; }
    std::vector<Thread> threads() const;
    int busOwner() const;   // the thread that carries out the next instruction
    calcu::machine::DebugTarget& target(int thread) const;
    // The library's name of the thread's target ("SC7852").
    calcu::machine::DebugTargetId targetId(int thread) const;
    int threadOf(std::size_t targetIndex) const { return static_cast<int>(targetIndex) + 1; }
    // The target index of `thread` (one past the last names the last).
    std::size_t targetIndex(int thread) const { return indexOf(thread); }
    // The thread of the target called `id`; 0: none.
    int threadNamed(const calcu::machine::DebugTargetId& id) const;
    // Thread::name of `thread`; empty: none.
    std::string threadName(int thread) const;

    // Now, and before each instruction of the history (newest first, at most `count`).
    std::vector<Register> registers(int thread) const;
    std::vector<calcu::machine::HistoryEntry> history(int thread, std::size_t count) const;
    std::vector<Register> registersOf(int thread, const calcu::machine::HistoryEntry& entry) const;
    bool readRegister(int thread, const std::string& name, std::uint64_t* value) const;
    bool writeRegister(int thread, const std::string& name, std::uint64_t value) const;
    std::uint16_t pc(int thread) const;
    // Moves the PC: the register "PC" (SC61860, Z80), else "P" (LH580x);
    // false when the target did not take it.
    bool setPc(int thread, std::uint16_t addr) const;
    // `second`: the space after the code space.
    bool peek(int thread, bool second, std::uint16_t addr, std::uint8_t* value) const;
    bool poke(int thread, bool second, std::uint16_t addr, std::uint8_t value) const;
    std::vector<calcu::machine::NamedValue> memoryState(int thread) const;
    // Whether `key` holds for code at `addr` now: every field one of the
    // target's, and the target says so.
    bool qualifierHolds(int thread, const calcu::debugger::Qualifier& key, std::uint16_t addr) const;
    // Decoding of the code now, or of a history entry's cells; a target
    // that does not decode shows each cell as data.
    Decoded decode(int thread, std::uint16_t addr, const std::function<std::string(std::uint16_t)>& symbols = {}) const;
    Decoded decode(int thread, const calcu::machine::HistoryEntry& entry,
                   const std::function<std::string(std::uint16_t)>& symbols = {}) const;
    calcu::debugger::ExpressionContext expressionContext(int thread,
                                                         std::function<bool(const std::string&, std::int64_t*)> symbols = {}) const;

    // For the source map: bank state and side-effect-free code reads.
    calcu::debugger::BankMatch bankMatch() const;
    calcu::debugger::CodePeek codePeek() const;

private:
    std::size_t indexOf(int thread) const;
    calcu::machine::Debugging* m_debugging;
};

} // namespace calcu::dap
