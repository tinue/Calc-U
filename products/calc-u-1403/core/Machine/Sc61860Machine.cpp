#include "Machine/Sc61860Machine.hpp"

#include <algorithm>

using namespace calcu::machine;

namespace c1403 {

namespace {

const CapabilityId kTraceId{"cpu/c1403.trace-records"};

void put16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}
void put32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}
void put64(std::vector<std::uint8_t>& out, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}

} // namespace

Ticks Sc61860Machine::advance(Ticks atLeast) {
    Ticks ran = 0;
    while (ran < atLeast) {
        if (records_.on && executes()) {
            const Registers before = registers();
            std::uint8_t code[3];
            codeAt(before.pc, code);
            const Ticks at = ticks_;
            const int n = runOne();
            const Registers r = registers();
            auto& out = records_.pending;
            out.push_back(kRecordInstruction);
            put64(out, at);
            put16(out, before.pc);
            out.push_back(before.bank);
            out.insert(out.end(), code, code + 3);
            out.insert(out.end(), {r.a, r.b, r.i, r.j});
            put16(out, r.x);
            put16(out, r.y);
            out.insert(out.end(), {r.p, r.q, r.r});
            put16(out, r.dp);
            out.push_back(static_cast<std::uint8_t>((r.c ? 1 : 0) | (r.z ? 2 : 0)));
            ++records_.count;
            ticks_ += static_cast<Ticks>(n);
            ran += static_cast<Ticks>(n);
        } else {
            const int n = std::max(1, runOne());
            ticks_ += static_cast<Ticks>(n);
            ran += static_cast<Ticks>(n);
        }
    }
    return ran;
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
    pending.clear();
    count = 0;
    out.insert(out.end(), {'S', 'C', '6', '1', kTraceVersion, kRecordStart});
    put32(out, m_.descriptor().tickRate);
    return true;
}

bool Sc61860Machine::Records::take(std::vector<std::uint8_t>& out, std::uint64_t budget) {
    const std::size_t whole = std::min<std::size_t>(pending.size(), budget / kInstructionRecordBytes * kInstructionRecordBytes);
    out.insert(out.end(), pending.begin(), pending.begin() + static_cast<std::ptrdiff_t>(whole));
    pending.erase(pending.begin(), pending.begin() + static_cast<std::ptrdiff_t>(whole));
    return pending.empty();
}

void Sc61860Machine::Records::end(std::vector<std::uint8_t>& out) {
    out.insert(out.end(), pending.begin(), pending.end());
    pending.clear();
    out.push_back(kRecordEnd);
    put32(out, count);
    on = false;
}

} // namespace c1403
