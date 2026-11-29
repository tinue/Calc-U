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
    const bool check = d && d->checking();
    if (!check && !(d && d->feed())) {   // the fast path: golden runs, a running machine
        while (ran < atLeast) ran += one();
        return ran;
    }
    ExecutionFeed& feed = d->feed();
    while (ran < atLeast) {
        wakeIfDue();   // the instruction a key wakes is checked and counted too
        const bool instruction = executes();
        const auto at = static_cast<std::uint16_t>(d->nextAddress());
        if (instruction && check && d->stopBefore()) break;
        const auto bank = d->bankAt(Sc61860Debugging::kMemory, at);   // before the instruction can switch it
        const Ticks start = ticks_;
        ran += one();
        if (!instruction) continue;
        if (feed) feed.ran(at, bank);
        if (check && d->stopAfter(at, bank, start)) break;
    }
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
    std::uint8_t code[3];
    codeAt(before.pc, code);
    const int n = runOne();
    const Registers r = registers();
    records_.buffer.record(kRecordInstruction)
        .u64(ticks_)
        .u16(before.pc)
        .u8(before.bank)
        .bytes(code)
        .u8(r.a)
        .u8(r.b)
        .u8(r.i)
        .u8(r.j)
        .u16(r.x)
        .u16(r.y)
        .u8(r.p)
        .u8(r.q)
        .u8(r.r)
        .u16(r.dp)
        .u8(static_cast<std::uint8_t>((r.c ? 1 : 0) | (r.z ? 2 : 0)));
    ++records_.count;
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
    buffer.clear();   // empty already: end() took it all
    count = 0;
    calcu::debugger::appendTraceHeader(out, {kTraceMagic, kTraceVersion, kTraceModelPc1403H});
    calcu::debugger::TraceRecord(out, calcu::debugger::kTraceSessionStart)
        .u64(static_cast<std::uint64_t>(std::time(nullptr)))
        .u32(m_.descriptor().tickRate);
    return true;
}

void Sc61860Machine::Records::end(std::vector<std::uint8_t>& out) {
    buffer.take(out, ~std::uint64_t{0});
    calcu::debugger::TraceRecord(out, calcu::debugger::kTraceSessionEnd).u32(count);
    on = false;
}

} // namespace c1403
