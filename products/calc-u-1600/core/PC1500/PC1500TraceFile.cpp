#include "PC1500TraceFile.hpp"

#include <ctime>

using calcu::debugger::TraceRecord;

namespace {

// ── Format constants ─────────────────────────────────────────────────────
// MUST match tools/read_trace.py's constant block. The session start, end
// and gap types are the trace container's.
constexpr uint32_t kMagic   = 0x50433135;  // 'PC15'
constexpr uint16_t kVersion = 4;  // the Z-80's frames carry its bank selects

enum RecType : uint8_t {
    kRecTraceEvent    = 0x02, // CpuFrame (LH5801-shaped): PC-1500/1500A's own CPU, or PC-1600's LH5803
    kRecTraceEventZ80 = 0x04, // Z80CpuFrame-shaped: PC-1600's SC7852
};

} // namespace

PC1500TraceFile::PC1500TraceFile() {
    m_buffer.header({kMagic, kVersion, 0});   // the header names no model
    m_buffer.record(calcu::debugger::kTraceSessionStart).u64(static_cast<uint64_t>(std::time(nullptr)));
}

bool PC1500TraceFile::take(std::vector<uint8_t>& out, uint64_t budget) { return m_buffer.take(out, budget); }

void PC1500TraceFile::writeFrame(const CpuFrame& f) {
    // 25-byte TRACE_EVENT payload -- field order MUST match read_trace.py's
    // `<IHHB BBBBBBB HB BBB H B` unpack (trailing B = cpuId).
    m_buffer.record(kRecTraceEvent)
        .u32(f.seqno)
        .u16(f.pc)
        .u16(f.opcode)
        .u8(f.cycles)
        .u8(f.a)
        .u8(f.xl)
        .u8(f.xh)
        .u8(f.yl)
        .u8(f.yh)
        .u8(f.ul)
        .u8(f.uh)
        .u16(f.s)
        .u8(f.t)
        .u8(f.pu)
        .u8(f.pv)
        .u8(f.disp)
        .u16(f.tm)
        .u8(f.cpuId);
    m_eventCount++;
}

void PC1500TraceFile::writeFrame(const Z80CpuFrame& f) {
    // 32-byte TRACE_EVENT_Z80 payload -- field order MUST match
    // read_trace.py's `<IHHBB HHHHHHH BBBBB BBB` unpack.
    m_buffer.record(kRecTraceEventZ80)
        .u32(f.seqno)
        .u16(f.pc)
        .u16(f.opcode)
        .u8(f.cycles)
        .u8(f.cpuId)
        .u16(f.af)
        .u16(f.bc)
        .u16(f.de)
        .u16(f.hl)
        .u16(f.ix)
        .u16(f.iy)
        .u16(f.sp)
        .u8(f.i)
        .u8(f.r)
        .u8(f.iff1 ? 1 : 0)
        .u8(f.iff2 ? 1 : 0)
        .u8(f.im)
        .u8(f.banks.port31)
        .u8(f.banks.port3d)
        .u8(f.banks.port28);
    m_eventCount++;
}

void PC1500TraceFile::writeGap(uint32_t lostFrames) { m_buffer.gap(lostFrames); }

void PC1500TraceFile::finish() {
    if (m_finished) return;
    m_finished = true;
    m_buffer.record(calcu::debugger::kTraceSessionEnd).u32(m_eventCount);
}
