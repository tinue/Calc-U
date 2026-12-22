#pragma once
#include <vector>

#include "dap/DapProduct.hpp"
#include "debugger/BuildAndLoad.hpp"

// ── The SC61860 models' part of the DAP server ──────────────────────────
//
// Build & Load through the program loader (core/Program: a .bin at an
// address, a CSAVE M image at its own), started with CALL, and where each
// ROM image is seen, for the ROM sources.

namespace c1403 {

// Build & Load: `request.bin` into the machine's RAM, its listing bound to
// the loaded range.
calcu::debugger::LoadResult loadProgram1403(calcu::machine::Machine&, const calcu::debugger::LoadRequest&,
                                            calcu::debugger::SourceMap&, const calcu::debugger::BankMatch&,
                                            const calcu::debugger::CodePeek&);

// Where the ROM images of every model are seen.
std::vector<calcu::dap::RomPlacement> romPlacements1403();

} // namespace c1403
