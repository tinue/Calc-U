#pragma once
#include "machine/Ids.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Debug targets: what a machine offers the run control for each processor
// it models. Part of the machine interface, so it names no processor and
// no model and stays on the standard library. Register and cell values are
// 64-bit unsigned.
//
// Everything is called on the session's thread, between two advances or
// from inside one (the observer); nothing holds a lock or throws.

namespace calcu::machine {

struct RegisterInfo {
    std::string name;        // as the processor's documentation writes it ("PC", "AF'"); shown so, looked up ignoring case
    int bits = 8;            // 1..64
    bool writable = true;
    // A status register: the names of its flag bits, least significant
    // first ("" for a bit without one); empty for any other register.
    std::vector<std::string> flags;
};

// A bank of a window a person writes as text ("3a"): one that is two
// memories, told apart by a selection that is no vertical bank of the
// window. Its number is then taken only by these names.
struct NamedBank {
    std::string name;
    std::uint32_t bank = 0, vbank = 0;     // the BankSelect it stands for
    bool operator==(const NamedBank&) const = default;
};

// Cells [first, first + count) of a space are reached by bank (and,
// with vbanks, by vertical bank) whichever is switched in. Its banks are
// firstBank … firstBank + banks - 1: the product's own numbers, the ones
// its qualifier and trace use.
struct BankWindow {
    std::uint64_t first = 0, count = 0;
    std::uint32_t banks = 0, vbanks = 0;   // vbanks 0: none
    std::uint32_t firstBank = 0;
    std::vector<NamedBank> named;
    bool operator==(const BankWindow&) const = default;
};

struct SpaceInfo {
    std::string name;                  // "memory", "io", "io-written"
    int cellBits = 8;                  // 1..64
    std::uint64_t size = 0;            // cells
    bool writtenView = false;          // "<space>-written", read-only, a cell may hold none
    std::vector<BankWindow> banked;
};

struct QualifierField {
    std::string name;                  // "bank"
    std::vector<std::string> values;   // "0".."3"
};

struct TargetOffers {
    bool watches = false, stepOverOut = false, decode = false;
    bool accessMarks = false;                  // reports its accesses to Checks::accesses
    std::size_t history = 0;                   // entries kept; 0: no history
    std::vector<QualifierField> qualifier;     // empty: none
};

struct TargetInfo {
    DebugTargetId name;                        // as the descriptor names it
    std::vector<RegisterInfo> registers;
    std::vector<SpaceInfo> spaces;
    std::size_t codeSpace = 0;                 // index into spaces: what a breakpoint's address means
    TargetOffers offers;
    std::string label;                         // its name for a person ("Z80 (SC7852)"); empty: name
    bool bigEndian = false;                    // a word in memory: its high cell first
};

struct BankSelect {
    std::optional<std::uint32_t> bank, vbank;  // none: as the processor sees it now; bank in the window's numbers
};

// Where a write goes: the space and bank selection of DebugTarget::poke.
struct WriteSelect {
    std::size_t space = 0;
    BankSelect bank;
};

// What a write of the debugger to a cell would reach, known without writing.
enum class CellKind {
    Unknown,   // the target does not say
    Memory,    // RAM, a memory module: a write stores the byte and does nothing else
    Fixed,     // ROM, no memory: nothing is stored
    Device,    // a device's register (I/O): a write has effects
};

struct CellRead {
    enum Kind { Value, Unreadable, NoneWritten } kind = Value;
    std::uint64_t value = 0;
};

struct HistoryEntry {
    std::uint64_t address = 0;
    std::vector<std::uint64_t> registers;      // before the instruction, in the order of info().registers
    std::optional<std::string> text;
    bool interrupt = false;                    // an interrupt taken at `address`, no instruction
    std::vector<std::uint64_t> code;           // the instruction's cells as it ran; empty: not kept
};

struct Decoded {
    std::string text;
    std::uint32_t cells = 1;
};

// What a decode reads: the code space now, or the cells it is given (a
// history entry's), with names for the addresses it shows.
struct DecodeInput {
    const std::vector<std::uint64_t>* code = nullptr;   // from the address on; null: the code space now
    std::function<std::string(std::uint64_t address)> name;   // "" or unset: the address as a number
};

struct NamedValue {
    std::string name, value;
};

// What step over and out need, and where a disassembly made on the fly
// ends: after an unconditional transfer (Jump, Return), the next cells
// need not be code.
enum class Flow { Other, Call, Return, CondReturn, Jump };

struct WatchRange {
    std::size_t space = 0;
    std::uint64_t first = 0, count = 1;
    bool read = false, write = true;
};

class DebugTarget {
public:
    virtual const TargetInfo& info() const = 0;
    virtual std::uint64_t nextAddress() const = 0;
    virtual std::uint64_t readRegister(std::size_t) const = 0;                       // pre-execution
    virtual bool writeRegister(std::size_t, std::uint64_t) = 0;                      // false: refused, nothing changed
    virtual CellRead peek(std::size_t space, std::uint64_t address, BankSelect) const = 0;   // no effect
    virtual bool poke(std::size_t space, std::uint64_t address, std::uint64_t value, BankSelect) = 0;
    // What poke() there would reach, without writing (no effect).
    virtual CellKind cellKind(std::size_t space, std::uint64_t address, BankSelect) const {
        (void)space;
        (void)address;
        return CellKind::Unknown;
    }
    virtual std::vector<HistoryEntry> history(std::size_t count) const {   // newest first
        (void)count;
        return {};
    }
    virtual std::optional<Decoded> decode(std::uint64_t address) const {
        (void)address;
        return std::nullopt;
    }
    virtual std::optional<Decoded> decodeWith(std::uint64_t address, const DecodeInput& in) const {
        return in.code ? std::nullopt : decode(address);
    }
    // Registers by name, ignoring case: every name info() lists, and a flag
    // of a status register as <flag>F (CF); a target may take more names (a half of a
    // register pair). The defaults go through readRegister(index).
    virtual bool readRegisterNamed(std::string_view name, std::uint64_t* value) const;
    virtual bool writeRegisterNamed(std::string_view name, std::uint64_t value);
    // What selects the memory the processor sees now, as a person reads it:
    // {"PV", "1"}, {"Page B (4000-7FFF)", "bank 3"}.
    virtual std::vector<NamedValue> memoryState() const { return {}; }
    virtual std::vector<std::string> qualifierNow() const { return {}; }   // a value per field
    // A wanted qualifier holds "" for a field left free; the target checks it.
    virtual bool qualifierMatches(const std::vector<std::string>& wanted, std::uint64_t address) const {
        (void)wanted;
        (void)address;
        return true;
    }
    // Why `wanted` can never hold for code at `address` as written, for a
    // message that names what to write instead; "" where it can. A
    // breakpoint or a listing so qualified is refused, not left silent.
    virtual std::string qualifierRefused(const std::vector<std::string>& wanted, std::uint64_t address) const {
        (void)wanted;
        (void)address;
        return {};
    }
    // Where a write to `address` of the code space goes under `wanted` (a
    // value per qualifier field, "" for a field left free): the space and
    // bank selection for poke(); none: the target writes no such way. The
    // default takes a field `bank` as the bank of the code space's window
    // there (a bank the window names, "3a", by its name; else its number,
    // which a named bank's number is not) and refuses any other field.
    virtual std::optional<WriteSelect> writeSelect(const std::vector<std::string>& wanted, std::uint64_t address) const;
    virtual Flow flowAt(std::uint64_t address) const {   // stepOverOut only
        (void)address;
        return Flow::Other;
    }
    virtual std::uint64_t callDepth() const { return 0; }   // grows with a call; stepOverOut only
    // Code that only passes control on (the ROM's switching between
    // banks): a step that starts outside it does not stop in it.
    virtual bool passThrough(std::uint64_t address) const {
        (void)address;
        return false;
    }
    virtual std::uint64_t retired() const = 0;              // instructions carried out
    virtual void setBreakpoints(std::vector<std::uint64_t> addresses) = 0;   // checked only while Checks say so
    virtual bool setWatches(std::vector<WatchRange>) { return false; }       // false: no watches
    // The bank switched in at that address now; none outside a bank window
    // or where the target does not say.
    virtual std::optional<std::uint32_t> bankAt(std::size_t space, std::uint64_t address) const {
        (void)space;
        (void)address;
        return std::nullopt;
    }

protected:
    ~DebugTarget() = default;
};

// ── The machine's side ────────────────────────────────────────────

struct InstructionEvent {
    std::size_t target = 0;
    std::uint64_t address = 0, nextAddress = 0;
    std::uint32_t marks = 0;   // a product's facts about the instruction, passed on unread
    // The bank switched in at `address` when the instruction ran (in the
    // code space); none outside a bank window or where the target does not say.
    std::optional<std::uint32_t> bank;
    // With the bank, its vertical bank where the window tells memories of
    // one bank apart by one (its vbanks, or a named bank's); else none.
    std::optional<std::uint32_t> vbank;
};

class InstructionObserver {   // the run control
public:
    virtual bool stopAfter(const InstructionEvent&) = 0;   // true: the advance ends after it

protected:
    ~InstructionObserver() = default;
};

// Every read and write of a cell an instruction makes, for the coverage's
// marks: the same accesses a watch sees (fetching an instruction is none),
// the bank that of the cell accessed, as bankAt() gives it at the access.
class AccessObserver {   // the run control
public:
    virtual void accessed(std::size_t target, std::size_t space, std::uint64_t address,
                          std::optional<std::uint32_t> bank, bool write) = 0;

protected:
    ~AccessObserver() = default;
};

// The instructions a machine carries out, fed by the machine itself from
// its step while one is set (Debugging::setExecutionSink): no check and no
// observer needed, and it stays set across advances, so an instruction run
// outside an advance counts too. `address` is where the instruction
// started, `bank` and `vbank` as InstructionEvent's. A machine feeds it
// through an ExecutionFeed.
class ExecutionSink {   // the run control's execution counter
public:
    virtual void ran(std::size_t target, std::uint64_t address, std::optional<std::uint32_t> bank,
                     std::optional<std::uint32_t> vbank) = 0;
    // The exec counts of a target's code space outside any bank as one
    // array: the count of `address` in [first, first + size) is
    // exec[address - first]; size 0: none. Valid until the sink is set again.
    struct Direct {
        std::uint64_t* exec = nullptr;
        std::uint64_t first = 0, size = 0;
    };
    virtual Direct direct(std::size_t target) {
        (void)target;
        return {};
    }

protected:
    ~ExecutionSink() = default;
};

// A machine's hold on the sink of one target: an instruction outside any
// bank counted straight into the sink's array, any other given to ran().
class ExecutionFeed {
public:
    void set(ExecutionSink* s, std::size_t target = 0) {
        sink_ = s;
        target_ = target;
        direct_ = s ? s->direct(target) : ExecutionSink::Direct{};
    }
    explicit operator bool() const { return sink_ != nullptr; }
    void ran(std::uint64_t address, std::optional<std::uint32_t> bank = std::nullopt,
             std::optional<std::uint32_t> vbank = std::nullopt) {
        if (!bank && address - direct_.first < direct_.size) ++direct_.exec[address - direct_.first];
        else sink_->ran(target_, address, bank, vbank);
    }

private:
    ExecutionSink* sink_ = nullptr;
    std::size_t target_ = 0;
    ExecutionSink::Direct direct_;
};

struct Checks {
    bool breakpoints = false, watches = false;
    InstructionObserver* observer = nullptr;
    // Set only while the coverage wants marks; a target that offers
    // accessMarks calls it once per access, beside any watch, the others
    // leave it alone.
    AccessObserver* accesses = nullptr;
};

struct WatchHit {
    std::size_t space = 0;
    std::uint64_t address = 0;
    bool write = false;
    std::optional<std::uint64_t> value;   // the value read or written; none where the target does not say
    std::uint64_t pc = 0;                 // the address of the instruction that made the access
    // The bank of that instruction, as InstructionEvent::bank and vbank.
    std::optional<std::uint32_t> bank, vbank;
    // The machine's ticks when that instruction started, as its trace
    // stamps it; none where the target does not say.
    std::optional<std::uint64_t> cycle;
};

struct DebugStop {
    enum Kind { Breakpoint, Watch, Observer } kind = Observer;
    std::size_t target = 0;
    std::uint64_t address = 0;        // Breakpoint: where the target stands
    std::vector<WatchHit> hits;       // Watch: every hit of the instruction
};

// A machine's debug targets with the checks of its advance.
// Machine::advance(atLeast) keeps its signature: while Checks are set it
// stops early, before an instruction at a breakpoint of its target, after
// an instruction that hit a watch, or after one for which the observer
// said stop, and returns the ticks run; the stop is read with takeStop().
// Fetching an instruction is no access for a watch.
class Debugging {
public:
    virtual std::size_t targetCount() const = 0;
    virtual DebugTarget& target(std::size_t) = 0;   // in the descriptor's order
    virtual const DebugTarget& target(std::size_t i) const = 0;
    virtual std::size_t current() const = 0;        // the target that carries out the next instruction
    virtual void setChecks(const Checks&) = 0;      // read by advance(); all off: the fast path
    virtual std::optional<DebugStop> takeStop() = 0;   // why the last advance ended early; clears it
    // Its breakpoint where it stands is passed once; a pass another target
    // had is dropped.
    virtual void passOnce(std::size_t target) = 0;
    // The sink each instruction of every target goes to, from now until
    // the next call (nullptr: none). False: the machine feeds none, and the
    // run control counts through the observer instead.
    virtual bool setExecutionSink(ExecutionSink*) { return false; }

protected:
    ~Debugging() = default;
};

} // namespace calcu::machine
