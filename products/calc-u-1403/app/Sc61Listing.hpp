#pragma once
#include <string>
#include <vector>

#include "debugger/Listing.hpp"
#include "debugger/Symbols.hpp"

// ── Calc-U-1403's listing formats ───────────────────────────────────────
//
// The listings of the SC61860 assembler sc61 (Rev 0.04, `sc61 <file> /b`:
// the .lst beside the source), for the library's listing reader
// (debugger/Listing.hpp), the DAP's and the harness debugger's:
//
//   SC61860 ASSEMBLER Rev 0.04 - ASSEMBLY LIST OF [t.asm]
//   00002:E030  0205      4      START:       LIA     5
//   00004:E034  78E03C    8                   CALL    SUB
//   00012:E041  01020304         TAB:         DB      1,2,3,4,5,6
//               0506                                              more bytes of the line above
//   00275:4000                   V0A_00:                          no bytes: not kept
//   ...
//   SC61860 ASSEMBLER Rev 0.04 - MAP LIST OF [t.asm]
//    START           :   E030h         SUB             :   E03Ch
//    START ADDRESS   = E030h
//
// A line is NNNNN (its line in the source the header names, relative to
// the listing), ':', its address, two spaces, its bytes; the MAP LIST
// gives the labels and equates. sc61 prints the line numbers itself, so
// no source is read to place a line.

namespace c1403 {

// cuasm's debug info (debugger/CuasmListing), then sc61.
const calcu::debugger::ListingFormats& listingFormats1403();

// The harness debugger's `symbols`: a `.SYMBOLS:` table, an sc61 listing.
std::vector<const calcu::debugger::SymbolReader*> symbolReaders1403();

// The parser, exposed for tests.
bool detectSc61(const std::vector<std::string>& text);
bool parseSc61(const calcu::debugger::ListingInput& in, calcu::debugger::Listing* out, std::string* error);

} // namespace c1403
