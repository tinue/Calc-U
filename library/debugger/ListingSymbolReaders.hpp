#pragma once
#include <vector>

#include "debugger/Symbols.hpp"

// ── Symbols of the products' listings ────────────────────────────────────
//
// The symbol readers of every product: one for a `.SYMBOLS:` table, then
// one for cuasm's debug info (debugger/CuasmListing), each taking the
// files it detects (a table wins over the debug info). They read the
// labels and equates of the file as the harness's `symbols` took it.

namespace calcu::debugger {

std::vector<const SymbolReader*> listingSymbolReaders();

} // namespace calcu::debugger
