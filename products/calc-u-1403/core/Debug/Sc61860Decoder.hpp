#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "machine/DebugTarget.hpp"

// One SC61860 instruction as text, spelt as the SC61 cross assembler
// (Rev 0.04) writes and accepts it, so that the debugger's disassembly reads
// as the program's listing: the mnemonics of the opcode table
// (CPU/Sc61860Opcodes.inc), numbers as $12 and $E03C, a relative jump with
// its target address, an address through `name` where it gives one.
//
//   LII $12        LIDP $E03C     JRNZP $E040    CAL $1D48      LP $3F
//   CASE1 $02,$E050               CASE2
//
// An opcode the SC61 has no mnemonic for is a DB of its bytes, the table's
// mnemonic as the comment ("DB $D7,$12 ; CPID $12"); one no source
// documents a DB alone ("DB $16"). CASE2's cells take in its table (the
// entries and the default) when the CASE1 that counts them stands right
// before it, else the opcode alone.

namespace c1403 {

struct Sc61860Instruction {
    std::string text;
    std::uint32_t cells = 1;
    calcu::machine::Flow flow = calcu::machine::Flow::Other;
};

// A code cell at an address; none where the decoder may not look.
using Sc61860Fetch = std::function<std::optional<std::uint8_t>(std::uint16_t)>;
// The name of an address; "" for none.
using Sc61860Names = std::function<std::string(std::uint64_t)>;

Sc61860Instruction decodeSc61860(std::uint16_t address, const Sc61860Fetch& fetch, const Sc61860Names& names = {});

// What step over and out need of an opcode: CALL, CAL and CASE1 (which puts
// the return address of its CASE2's call on the stack) call, RTN returns.
calcu::machine::Flow sc61860Flow(std::uint8_t opcode);

} // namespace c1403
