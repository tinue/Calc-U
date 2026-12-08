#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "machine/DebugTarget.hpp"

// SC61860 code as the debugger reads it, through cuasm's decoder
// (libsharpdx): an instruction in cuasm syntax (Calc-U-Asm docs/syntax.md
// §12, as `cuasm disasm` and the SDK's ROM sources write it), and per
// opcode what step over and out need and how many cells the history keeps.
//
//   lia 0x0A       lidp 0x3C00    jrnzp 0xE040   cal 0x1D48     lp 0x3F
//   ptc 2, 0xE050  dtc            .db 0x16 ; unknown opcode
//
// A dtc's cells take in its table (the entries and the default) when the
// ptc that counts them stands right before it, else the opcode alone: a
// linear decode cannot tell the table from code.

namespace c1403 {

// A code cell at an address; none where the decoder may not look (read as 0).
using Sc61860Cell = std::function<std::optional<std::uint8_t>(std::uint16_t)>;
// The name of an address; "" for none.
using Sc61860Name = std::function<std::string(std::uint64_t)>;

std::optional<calcu::machine::Decoded> decodeSc61860Code(std::uint16_t address, const Sc61860Cell& cell,
                                                         const Sc61860Name& name = {});

// What step over and out need of an opcode: CALL, CAL and PTC (which puts
// the return address of its dtc's call on the stack) call, RTN returns;
// JP, JRP, JRM and DTC (to its table's address or its default) jump.
calcu::machine::Flow sc61860StepFlow(std::uint8_t opcode);

// The cells of the instruction an opcode starts (a dtc alone: 1).
std::uint8_t sc61860Cells(std::uint8_t opcode);

} // namespace c1403
