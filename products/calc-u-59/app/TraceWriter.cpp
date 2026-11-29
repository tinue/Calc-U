#include "TraceWriter.hpp"

#include "debugger/TraceFormat.hpp"

namespace cu59 {

namespace {

using calcu::debugger::TraceRecord;

// The session start, end and gap types are the trace container's; 0x04
// (USER_EVENT, the key and card records) is never written.
constexpr uint8_t kTraceEvent = 0x02;

constexpr uint32_t kMagic = 0x54493539;  // 'TI59'
// The trace format has one version; a reader refuses any other.
constexpr uint16_t kVersion = 2;

} // namespace

std::string TraceWriter::baseFileName(const ModelId& model) { return info(model).traceFileName; }

void TraceWriter::sessionStart(std::vector<uint8_t>& out, const ModelId& model, uint64_t epochSeconds) {
    const uint16_t code = info(model).traceCode;   // 0 = TI-59, 1 = TI-58, 2 = TI-58C
    calcu::debugger::appendTraceHeader(out, {kMagic, kVersion, code});
    TraceRecord(out, calcu::debugger::kTraceSessionStart).u64(epochSeconds).u8(static_cast<uint8_t>(code));
}

void TraceWriter::event(std::vector<uint8_t>& out, const CpuFrame& f) {
    TraceRecord d(out, kTraceEvent);
    // Every frame is written, no deduplication, to keep the exact execution trace.
    d.u32(0);  // suppressed count, always 0
    d.u32(f.seqno);
    d.u16(f.pc);
    d.u16(f.opcode);
    d.u16(f.fA);
    d.u16(f.fB);
    d.u16(f.KR);
    d.u16(f.SR);
    d.u16(f.EXT);
    d.u16(f.PREG);
    d.u16(f.flags);
    d.u16(f.m_libAddr);
    d.u8(f.R5);
    d.u8(f.digit);
    d.u8(f.RAM_ADDR);
    d.u8(f.RAM_OP);
    d.u8(f.REG_ADDR);
    d.u8(f.m_libAddrReadPos);
    d.u8(f.cycleWeight);
    d.u8(f.displayOn);
    d.u8(f.maxDigitDecay);
    // Registers A–E: one nibble per byte, index 0 = least significant digit.
    d.bytes(f.A);
    d.bytes(f.B);
    d.bytes(f.C);
    d.bytes(f.D);
    d.bytes(f.E);
    // Sout nibble-packed: low nibble = Sout[2i], high nibble = Sout[2i+1].
    for (int i = 0; i < 8; ++i)
        d.u8(static_cast<uint8_t>((f.Sout[2 * i] & 0x0F) | ((f.Sout[2 * i + 1] & 0x0F) << 4)));
}

void TraceWriter::gap(std::vector<uint8_t>& out, uint32_t count) { calcu::debugger::appendTraceGap(out, count); }

void TraceWriter::sessionEnd(std::vector<uint8_t>& out, uint32_t events) {
    // The format's suppressed-event total: always 0 (no deduplication).
    TraceRecord(out, calcu::debugger::kTraceSessionEnd).u32(events).u32(0);
}

} // namespace cu59
