#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Machine/TraceRecords.hpp"
#include "debugger/TraceFormat.hpp"
#include "machine/Machine.hpp"

// What every SC61860 board shares behind the machine interface: identity,
// emulated time in CPU cycles, keys by name, the trace records. A board's
// machine (Pc1403Machine, later the PC-1401's) supplies one instruction at
// a time and its parts. Nothing above the core names these classes.
//
// Taken from Calc-U-1600's SharpMachine where it fits; places, attach and
// the power-cycle sequence come with the peripherals.

namespace c1403 {

class Sc61860Debugging;

// advance() runs at full speed while no debugger check is set; with checks
// it stops before an instruction at a breakpoint, after one that hit a watch
// or after one the observer stops at (the Debugging's contract).
class Sc61860Machine : public calcu::machine::Machine {
public:
    const calcu::machine::MachineDescriptor& descriptor() const override { return descriptor_; }
    std::optional<calcu::machine::VariantId> variant() const override { return variant_; }
    calcu::machine::Ticks advance(calcu::machine::Ticks atLeast) override;
    calcu::machine::Ticks tickCount() const override { return ticks_; }
    calcu::machine::KeyCall keyDown(const calcu::machine::KeyId&) override;
    calcu::machine::KeyCall keyUp(const calcu::machine::KeyId&) override;
    std::size_t takeSound(std::span<std::int16_t>) override { return 0; }
    calcu::machine::Plugged plugged() const override { return {}; }
    std::vector<calcu::machine::CapabilityEntry> capabilities() const override;
    calcu::machine::Capability* capability(const calcu::machine::CapabilityId&) override;
    using calcu::machine::Machine::capability;
    std::vector<calcu::machine::DebugTargetId> debugTargets() const override { return descriptor_.debugTargets; }

protected:
    // `traceModel`: the model field of the trace header (TraceRecords.hpp).
    Sc61860Machine(calcu::machine::MachineDescriptor d, std::optional<calcu::machine::VariantId> v,
                   std::uint16_t traceModel)
        : descriptor_(std::move(d)), variant_(std::move(v)), traceModel_(traceModel) {}

    // The board's part.
    struct Registers {
        std::uint16_t pc, dp, x, y;
        std::uint8_t a, b, i, j, p, q, r, bank;
        bool c, z;
    };
    // One instruction (or a piece of a halt, or an idle stretch while
    // switched off); the cycles it took, at least 1.
    virtual int runOne() = 0;
    virtual Registers registers() const = 0;
    // The opcode at the PC and the two bytes after it, for the trace.
    virtual void codeAt(std::uint16_t pc, std::uint8_t out[3]) const = 0;
    // Whether the next runOne() executes an instruction (not a halt or off).
    virtual bool executes() const = 0;
    // Ends a halt that a key ends now, as runOne() would before its instruction.
    virtual void wakeIfDue() = 0;
    // The debug target whose checks advance() honours; nullptr: none.
    virtual Sc61860Debugging* debugger() { return nullptr; }
    virtual bool boardKey(const std::string& name, bool down) = 0;   // false: no such key

private:
    // One runOne(), with its trace record while the trace is on; its ticks.
    calcu::machine::Ticks one();

    // The trace: each instruction one record into the buffer the trace
    // session takes from after each piece of an advance.
    class Records final : public TraceRecords {
    public:
        explicit Records(Sc61860Machine& m) : m_(m) {}
        bool begin(std::vector<std::uint8_t>& out) override;
        bool take(std::vector<std::uint8_t>& out, std::uint64_t budget) override { return buffer.take(out, budget); }
        void end(std::vector<std::uint8_t>& out) override;
        bool on = false;
        calcu::debugger::TraceBuffer buffer;
        std::uint32_t count = 0;

    private:
        Sc61860Machine& m_;
    };

    calcu::machine::MachineDescriptor descriptor_;
    std::optional<calcu::machine::VariantId> variant_;
    std::uint16_t traceModel_;
    calcu::machine::Ticks ticks_ = 0;
    Records records_{*this};
};

} // namespace c1403
