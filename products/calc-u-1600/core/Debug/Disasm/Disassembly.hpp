#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "sharpdx/SharpDx.hpp"

// ── The debugger's disassembler ──────────────────────────────────────────
//
// disasm::decode reads one instruction through cuasm's decoder (libsharpdx's
// cuasm_decode, sharpdx::decode) and writes it in cuasm syntax, as
// `cuasm disasm` and the SDK's ROM sources do. It reads through a
// caller-supplied byte fetch, so it works on live, bank-switched memory
// through a side-effect-free peek as well as on a plain buffer in tests.
// Besides the text it classifies the instruction's control flow; step over
// and step out are built on that.

namespace disasm {

/// Reads one byte of code at `addr` -- must have no side effects.
using FetchFn = std::function<uint8_t(uint16_t addr)>;

/// Optional label lookup: the symbol for `addr`, or empty if none. Used to
/// print branch/call targets and absolute operands as names.
using SymbolFn = std::function<std::string(uint16_t addr)>;

enum class Flow : uint8_t {
    None,      ///< falls through to the next instruction
    Jump,      ///< unconditional transfer; `target` valid unless `indirect`
    CondJump,  ///< conditional transfer (branch, loop) or fall through
    Call,      ///< pushes a return address, then transfers (SJP, CALL, RST)
    CondCall,  ///< conditional Call (CALL cc, the LH5801's VCS/VZR/...)
    Vector,    ///< LH5801 VEJ/VMJ: a Call through the vector table at FFxx
    Return,    ///< pops the return address (RTN, RTI, RET, RETI, RETN)
    CondReturn,///< RET cc
    Halt,      ///< HLT / HALT / OFF: stops until an interrupt (or power on)
};

struct Decoded {
    std::string text;       ///< e.g. "lda (0x7A00)": cuasm syntax
    uint8_t     len = 1;    ///< instruction length in bytes, >= 1
    Flow        flow = Flow::None;
    bool        hasTarget = false; ///< `target` is a known static address
    uint16_t    target = 0;        ///< branch/jump/call target (Vector: the resolved handler)
};

/// Decodes the instruction at `addr` with cuasm's decoder (libsharpdx), in
/// cuasm syntax: `cpu` is Lh5801, Lh5803 or Z80u (the SC7852 runs the
/// Z80's undocumented instructions, so they are written as instructions).
/// A call through the LH580x's vector table (Vector, and the conditional
/// vcr … vvs) gets the handler as its target, read big-endian at the
/// vector's address FFxx through `fetch`. Length and flow are what the
/// CPU cores run: the LH5801's even opcodes F8-FE call through their
/// vector (cuasm writes them as `.db`), and the SC7852 runs a DD or FD
/// before an opcode without an index form as one instruction with it
/// (`.db 0xDD, 0xC9 ; ret`). Never fails: should libsharpdx refuse, the
/// byte at `addr` as `.db`.
Decoded decode(sharpdx::Cpu cpu, uint16_t addr, const FetchFn& fetch, const SymbolFn& symbols = {});

} // namespace disasm
