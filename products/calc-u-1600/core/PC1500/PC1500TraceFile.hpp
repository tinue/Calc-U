#pragma once
#include <cstdint>
#include <vector>

#include "../TraceTypes.hpp"
#include "debugger/TraceFormat.hpp"

// ── PC1500TraceFile ────────────────────────────────────────────────────────
//
// Core-side writer for Calc-U-1600's binary instruction-trace format, of
// every model: a PC-1600's file carries the frames of both its CPUs.
// This is the *only* writer of the
// format -- every trace of the app (the debugger's trace, the harness's
// `trace` command) goes through this same class, so there is nothing else
// that needs to stay in sync with it except the reader: `tools/read_trace.py`'s constant block and frame
// parsing MUST move together with this file's magic, version, the
// record-type enum, and both TRACE_EVENT field orders (25-byte
// LH5801-shaped -- CpuFrame, used by both the PC-1500/1500A's own CPU and
// the PC-1600's LH5803 co-processor -- and 32-byte Z80-shaped --
// Z80CpuFrame, the PC-1600's SC7852, with its bank selects).
//
// Both CPUs' frames land in ONE file (not two), tagged by `cpuId`
// (CpuFrame/Z80CpuFrame's own field, core/TraceTypes.hpp) -- safe because
// PC1600BusArbiter guarantees only one CPU ever executes at a time, and the
// machine drains both CPUs' trace rings on its own thread.
//
// The file is in the library's trace container (debugger/TraceFormat):
// this class gives the magic, the version and the records' payloads, the
// library's TraceBuffer keeps whole records until take() hands them on (the
// c1600.trace-records kind); the library's trace session writes, limits
// and ends the file.
//
// Not thread-safe. `PC1500Machine` only ever touches its instance from
// whichever thread is stepping the CPU.
class PC1500TraceFile {
public:
    /// The 16-byte file header and a SESSION_START record wait in the
    /// buffer.
    PC1500TraceFile();

    PC1500TraceFile(const PC1500TraceFile&) = delete;
    PC1500TraceFile& operator=(const PC1500TraceFile&) = delete;

    /// Writes one TRACE_EVENT record (LH5801-shaped -- the PC-1500/1500A's
    /// own CPU, or the PC-1600's LH5803 co-processor). Field groups not
    /// populated by the active TRACE_* flags are simply written as their
    /// zero-initialised `CpuFrame` values.
    void writeFrame(const CpuFrame& f);
    /// Writes one TRACE_EVENT_Z80 record (the PC-1600's SC7852).
    void writeFrame(const Z80CpuFrame& f);

    /// Writes a TRACE_GAP record: `lostFrames` instructions were
    /// overwritten in the ring before they could be drained.
    void writeGap(uint32_t lostFrames);

    /// Writes a SESSION_END record (with the running event count).
    /// Idempotent -- a second call is a no-op.
    void finish();

    /// Appends to `out` the bytes of whole records waiting, as many as fit
    /// in `budget`. False if records are left (the budget was not enough).
    bool take(std::vector<uint8_t>& out, uint64_t budget);

private:
    bool m_finished = false;
    uint32_t m_eventCount = 0;
    calcu::debugger::TraceBuffer m_buffer;   // what take() has not handed on
};
