#pragma once
#include <cstdint>

#include "dap/DapProduct.hpp"
#include "debugger/BuildAndLoad.hpp"
#include "DisplayFont1403.hpp"
#include "harness/DisplayText.hpp"

// ── Calc-U-1403's DAP server ────────────────────────────────────────────
//
// The product's part of the library's DAP server (library/dap/): the
// requests c1403/load, c1403/reset, c1403/display-text and c1403/quit of
// its VS Code extension, the attach keys of app/AttachKeys1403, the one CPU
// (the SC61860 target), cuasm's debug info as listings (debugger/CuasmListing)
// bound to a ROM bank by `bank`, Build & Load through the program loader
// (core/Program: a .bin at an address, a CSAVE M image at its own),
// started with CALL, and the display as the harness's `display-text`
// reads it. Every model of the product takes it; the Web has none.

namespace c1403 {

// [debug] dap-port where the settings have none, beside Calc-U-1600's 32168.
inline constexpr int kDefaultDapPort = 32140;

// Build & Load: `request.bin` into the machine's RAM, its listing bound to
// the loaded range.
calcu::debugger::LoadResult loadProgram1403(calcu::machine::Machine&, const calcu::debugger::LoadRequest&,
                                            calcu::debugger::SourceMap&, const calcu::debugger::BankMatch&,
                                            const calcu::debugger::CodePeek&);

// The product's DAP server, its display read with `font` (the host's ROM
// set's, which outlives the server).
calcu::dap::DapProduct dapProduct1403(const DisplayFont1403& font);

} // namespace c1403
