#pragma once

#include "debugger/BuildAndLoad.hpp"

// ── Build & Load ─────────────────────────────────────────────────────────
//
// Calc-U-1600's loader for the debugger's Build & Load: the one plan and
// writer of Load Program…'s machine code (sharp::loaders::planCode, loadCode) for
// a .bin, headerless or with a CE-158 / PC-1600 header, its listing read
// in the product's formats. Thread 1 is the main CPU, 2 the PC-1600's
// LH5803; the command that starts it is CALL or XCALL.

namespace debug {

calcu::debugger::LoadResult loadProgram(calcu::machine::Machine& machine, const calcu::debugger::LoadRequest& request,
                                        calcu::debugger::SourceMap& map, const calcu::debugger::BankMatch& match,
                                        const calcu::debugger::CodePeek& peek);

} // namespace debug
