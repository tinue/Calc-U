#pragma once
#include <string>
#include <vector>

#include "debugger/Listing.hpp"

// ── cuasm's debug info (calcu-asm-debug) ─────────────────────────────────
//
// The `.dbg.json` that `cuasm --debug` writes beside a program, for every
// product's listing formats (one entry of its ListingFormats):
//
//   {"format": "calcu-asm-debug", "version": 1, "cpu": "sc61860",
//    "sources": [{"id": 0, "path": "COUNT.asm", …}],
//    "outputs": [{"bank": null, "file": "COUNT.bin", "start": 32816, "size": 52, …}],
//    "lines_fields": ["output", "run_addr", "len", "source", "line", "col"],
//    "lines": [[0, 32816, 1, 0, 18, 9], …],
//    "phases": [{"output": 0, "load": 34900, "run": 31488, "size": 40}],
//    "symbols": [{"name": "START", "value": 32816, "kind": "label", …}, …]}
//
// Every line names its file and line, so no source is read to place it.
// The file carries no bytes: a line's bytes come from its output's plain
// file (`outputs[].file`), at the line's load address (its run address
// unless a phase moves it). Paths are relative to the `.dbg.json`'s
// directory. Symbols outside 0..FFFF (constants) are left out.

namespace calcu::debugger {

bool detectCuasm(const std::vector<std::string>& text);
bool parseCuasm(const ListingInput& in, Listing* out, std::string* error);

/// The entry for a product's ListingFormats.
inline constexpr ListingFormat kCuasmListing{"cuasm", detectCuasm, parseCuasm};

} // namespace calcu::debugger
