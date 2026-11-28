#pragma once
#include <cstdint>
#include <vector>

#include "machine/Capability.hpp"

// Calc-U-1403's trace records, as the machine offers them to the app's
// recorder. The format (docs/developer/Trace-Format.md), little-endian:
//   header   "SC61", version 1
//   0x01     session start: tick rate (u32)
//   0x02     one instruction, 29 bytes: cycle before it (u64), PC (u16),
//            bank latch (u8), the opcode and the two bytes after it (3),
//            then after it: A, B, I, J (4), X (u16), Y (u16), P, Q, R (3),
//            DP (u16), flags (u8: b0 C, b1 Z)
//   0x03     session end: instructions recorded (u32)
// tools/read_trace.py reads it.

namespace c1403 {

inline constexpr std::uint8_t kTraceVersion = 1;
inline constexpr std::uint8_t kRecordStart = 0x01, kRecordInstruction = 0x02, kRecordEnd = 0x03;
inline constexpr std::size_t kInstructionRecordBytes = 29;
inline constexpr std::size_t kEndRecordBytes = 5;

class TraceRecords : public calcu::machine::Capability {
public:
    static constexpr calcu::machine::KindId kKind{"c1403.trace-records"};
    calcu::machine::KindId kind() const override { return kKind; }

    virtual bool begin(std::vector<std::uint8_t>& out) = 0;   // false: a trace runs already
    // Whole records waiting, at most `budget` bytes; false: more were waiting.
    virtual bool take(std::vector<std::uint8_t>& out, std::uint64_t budget) = 0;
    virtual void end(std::vector<std::uint8_t>& out) = 0;     // the rest and the end record; recording off
};

} // namespace c1403
