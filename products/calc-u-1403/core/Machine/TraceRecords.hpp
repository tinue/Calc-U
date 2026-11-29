#pragma once
#include <cstdint>
#include <vector>

#include "debugger/TraceFormat.hpp"
#include "machine/Capability.hpp"

// Calc-U-1403's trace records, as the machine offers them to the app's
// recorder. The format (docs/developer/Trace-Format.md) is in the library's
// trace container (debugger/TraceFormat): the header with `SC61`, version 1
// and the model, then
//   0x01  session start: Unix time (u64), tick rate (u32)
//   0x02  one instruction, 28 bytes: cycle before it (u64), PC (u16),
//         bank latch (u8), the opcode and the two bytes after it (3), then
//         after it: A, B, I, J (4), X (u16), Y (u16), P, Q, R (3), DP (u16),
//         flags (u8: b0 C, b1 Z)
//   0x03  session end: instructions recorded (u32)
//   0x05  gap: instructions lost to the ring (u32)
// tools/read_trace.py reads it.

namespace c1403 {

inline constexpr std::uint32_t kTraceMagic = 0x53433631;   // 'SC61'
inline constexpr std::uint16_t kTraceVersion = 1;
inline constexpr std::uint16_t kTraceModelPc1403H = 0;
inline constexpr std::uint8_t kRecordInstruction = 0x02;
inline constexpr std::size_t kInstructionPayloadBytes = 28;
inline constexpr std::size_t kInstructionRecordBytes = calcu::debugger::kTraceRecordHeadBytes + kInstructionPayloadBytes;
inline constexpr std::size_t kEndRecordBytes = calcu::debugger::kTraceRecordHeadBytes + 4;

// One traced instruction as the CPU's ring holds it: where it ran from,
// and the registers it left.
struct InstructionFrame {
    std::uint64_t cycle = 0;   // the machine's tick count before the instruction
    std::uint16_t pc = 0;
    std::uint8_t bank = 0;     // the ROM bank latch
    std::uint8_t code[3]{};
    std::uint8_t a = 0, b = 0, i = 0, j = 0;
    std::uint16_t x = 0, y = 0;
    std::uint8_t p = 0, q = 0, r = 0;
    std::uint16_t dp = 0;
    std::uint8_t flags = 0;    // b0 C, b1 Z
};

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
