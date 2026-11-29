#include "Machine/Sc61860Machine.hpp"

#include <algorithm>
#include <ctime>

#include "Debug/Sc61860Debugging.hpp"

using namespace calcu::machine;

namespace c1403 {

namespace {

const CapabilityId kTraceId{"cpu/c1403.trace-records"};

} // namespace

Ticks Sc61860Machine::advance(Ticks atLeast) {
    Ticks ran = 0;
    Sc61860Debugging* d = debugger();
    ExecutionSink* sink = d ? d->sink() : nullptr;
    if (d && d->checking()) {
        while (ran < atLeast) {
            wakeIfDue();   // the instruction a key wakes is checked too
            const bool instruction = executes();
            const auto at = static_cast<std::uint16_t>(d->nextAddress());
            if (instruction && d->stopBefore()) break;
            const auto bank = d->bankAt(Sc61860Debugging::kMemory, at);   // before the instruction can switch it
            ran += one();
            if (instruction && sink) sink->ran(0, at, bank);
            if (instruction && d->stopAfter(at, bank)) break;
        }
        return ran;
    }
    if (sink) {   // counted without a check
        while (ran < atLeast) {
            wakeIfDue();
            const bool instruction = executes();
            const auto at = static_cast<std::uint16_t>(d->nextAddress());
            const auto bank = d->bankAt(Sc61860Debugging::kMemory, at);
            ran += one();
            if (instruction) sink->ran(0, at, bank);
        }
        return ran;
    }
    while (ran < atLeast) ran += one();
    return ran;
}

Ticks Sc61860Machine::one() {
    if (records_.on) wakeIfDue();   // so that the trace has the instruction a key wakes
    if (!records_.on || !executes()) {
        const int n = std::max(1, runOne());
        ticks_ += static_cast<Ticks>(n);
        return static_cast<Ticks>(n);
    }
    const Registers before = registers();
    InstructionFrame f;
    codeAt(before.pc, f.code);
    f.cycle = ticks_;
    f.pc = before.pc;
    f.bank = before.bank;
    const int n = runOne();
    const Registers r = registers();
    f.a = r.a;
    f.b = r.b;
    f.i = r.i;
    f.j = r.j;
    f.x = r.x;
    f.y = r.y;
    f.p = r.p;
    f.q = r.q;
    f.r = r.r;
    f.dp = r.dp;
    f.flags = static_cast<std::uint8_t>((r.c ? 1 : 0) | (r.z ? 2 : 0));
    records_.push(f);
    ticks_ += static_cast<Ticks>(n);
    return static_cast<Ticks>(n);
}

KeyCall Sc61860Machine::keyDown(const KeyId& id) {
    return boardKey(id.value, true) ? KeyCall::Done : KeyCall::UnknownKey;
}

KeyCall Sc61860Machine::keyUp(const KeyId& id) {
    return boardKey(id.value, false) ? KeyCall::Done : KeyCall::UnknownKey;
}

std::vector<CapabilityEntry> Sc61860Machine::capabilities() const {
    return {CapabilityEntry{TraceRecords::kKind, kTraceId, ComponentOwner{ComponentId{"cpu"}}}};
}

Capability* Sc61860Machine::capability(const CapabilityId& id) {
    return id == kTraceId ? &records_ : nullptr;
}

bool Sc61860Machine::Records::begin(std::vector<std::uint8_t>& out) {
    if (on) return false;
    on = true;
    buffer_.clear();   // the ring is empty: end() drained it
    count_ = 0;
    calcu::debugger::appendTraceHeader(out, {kTraceMagic, kTraceVersion, kTraceModelPc1403H});
    calcu::debugger::TraceRecord(out, calcu::debugger::kTraceSessionStart)
        .u64(static_cast<std::uint64_t>(std::time(nullptr)))
        .u32(m_.descriptor().tickRate);
    return true;
}

void Sc61860Machine::Records::push(const InstructionFrame& f) {
    ring_.push(f);
    if (++undrained_ >= kDrainEvery) drain();
}

void Sc61860Machine::Records::drain() {
    InstructionFrame frames[kDrainEvery];
    std::uint32_t lost = 0;
    for (;;) {
        const std::uint32_t n = ring_.drain(frames, kDrainEvery, &lost);
        if (lost != 0) buffer_.gap(lost);
        if (n == 0) break;
        for (std::uint32_t k = 0; k < n; ++k) {
            const InstructionFrame& f = frames[k];
            buffer_.record(kRecordInstruction)
                .u64(f.cycle)
                .u16(f.pc)
                .u8(f.bank)
                .bytes(f.code)
                .u8(f.a)
                .u8(f.b)
                .u8(f.i)
                .u8(f.j)
                .u16(f.x)
                .u16(f.y)
                .u8(f.p)
                .u8(f.q)
                .u8(f.r)
                .u16(f.dp)
                .u8(f.flags);
        }
        count_ += n;
    }
    undrained_ = 0;
}

bool Sc61860Machine::Records::take(std::vector<std::uint8_t>& out, std::uint64_t budget) {
    drain();
    return buffer_.take(out, budget);
}

void Sc61860Machine::Records::end(std::vector<std::uint8_t>& out) {
    drain();
    buffer_.take(out, ~std::uint64_t{0});
    calcu::debugger::TraceRecord(out, calcu::debugger::kTraceSessionEnd).u32(count_);
    on = false;
}

} // namespace c1403
