#pragma once
#include <cstdint>
#include <vector>

#include "debugger/TraceFormat.hpp"
#include "machine/Capability.hpp"

// The SC61860 models' trace records, as the machine offers them to the app's
// recorder. The format (docs/developer/Trace-Format.md) is in the library's
// trace container (debugger/TraceFormat): the header with `SC61`, version 1
// and the model, then
//   0x01  session start: Unix time (u64), tick rate (u32)
//   0x02  one instruction, 28 bytes: cycle before it (u64), PC (u16),
//         bank latch (u8), the opcode and the two bytes after it (3), then
//         after it: A, B, I, J (4), X (u16), Y (u16), P, Q, R (3), DP (u16),
//         flags (u8: b0 C, b1 Z)
//   0x03  session end: instructions recorded (u32)
// tools/read_trace.py reads it.

namespace c1403 {

inline constexpr std::uint32_t kTraceMagic = 0x53433631;   // 'SC61'
inline constexpr std::uint16_t kTraceVersion = 1;
inline constexpr std::uint16_t kTraceModelPc1403H = 0;
inline constexpr std::uint16_t kTraceModelPc1403 = 1;
inline constexpr std::uint16_t kTraceModelPc1401 = 2;
inline constexpr std::uint16_t kTraceModelPc1402 = 3;
inline constexpr std::uint16_t kTraceModelPc1421 = 4;
inline constexpr std::uint16_t kTraceModelPc1360 = 5;
inline constexpr std::uint16_t kTraceModelPc1261 = 6;
inline constexpr std::uint16_t kTraceModelPc1460 = 7;
inline constexpr std::uint16_t kTraceModelPc1350 = 8;
inline constexpr std::uint16_t kTraceModelPc1350J = 9;
inline constexpr std::uint8_t kRecordInstruction = 0x02;
inline constexpr std::size_t kInstructionPayloadBytes = 28;
inline constexpr std::size_t kInstructionRecordBytes = calcu::debugger::kTraceRecordHeadBytes + kInstructionPayloadBytes;

class TraceRecords : public calcu::machine::Capability {
public:
    static constexpr calcu::machine::KindId kKind{"c1403.trace-records"};
    calcu::machine::KindId kind() const override { return kKind; }

    // The header and the session start; false: a trace runs already.
    virtual bool begin(std::vector<std::uint8_t>& out) = 0;
    // Whole records waiting, at most `budget` bytes; false: more were waiting.
    virtual bool take(std::vector<std::uint8_t>& out, std::uint64_t budget) = 0;
    virtual void end(std::vector<std::uint8_t>& out) = 0;     // the rest and the end record; recording off
};

} // namespace c1403
