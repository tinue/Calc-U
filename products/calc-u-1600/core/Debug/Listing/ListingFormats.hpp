#pragma once

#include <string>
#include <vector>

#include "debugger/Listing.hpp"

// ── Calc-U-1600's listing formats ────────────────────────────────────────
//
// The listings of the assemblers for the PC-1500 and PC-1600, for the
// library's listing reader (debugger/Listing.hpp): sdas (sdaslh5801 /
// sdasz80 .lst and the linker's relocated .rst) and zasm .lst. Neither
// names the file of an included line, so both walk the listing against
// the sources (calcu::debugger::SourceWalker). cuasm's debug info is the
// library's (debugger/CuasmListing).

namespace debug {

/// cuasm, zasm, then sdas.
const calcu::debugger::ListingFormats& listingFormats();

// The parsers, exposed for tests.
bool detectSdas(const std::vector<std::string>& text);
bool parseSdas(const calcu::debugger::ListingInput& in, calcu::debugger::Listing* out, std::string* error);
bool detectZasm(const std::vector<std::string>& text);
bool parseZasm(const calcu::debugger::ListingInput& in, calcu::debugger::Listing* out, std::string* error);

} // namespace debug
