#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "debugger/Qualifier.hpp"
#include "debugger/SourceMap.hpp"

namespace calcu::machine {
class Machine;
}

// ── Build & Load ─────────────────────────────────────────────────────────
//
// What the debugger asks of a product to put a freshly assembled program
// into the machine: the product's loader writes it (no dialog: the address
// comes from the request, the file or its listing) and binds its listing
// to exactly the loaded range of the source map, replacing whatever
// listing an earlier load of that range brought. That is how the debugger
// knows which listing belongs to which bytes.

namespace calcu::debugger {

struct LoadRequest {
    std::string bin;                  ///< the program, in a format the product's loader reads
    std::string listing;              ///< its listing; empty = none
    std::string source;               ///< the listing's main source, if not derivable
    std::vector<std::string> symbols; ///< extra symbol files
    int thread = 1;                   ///< the debug target it is for, from 1
    Qualifier key;
    bool hasAddress = false;          ///< else the file's, else the listing's lowest address
    uint32_t address = 0;             ///< in `thread`'s address space
    bool hasEntry = false;            ///< else entrySymbol, else what the file says, else the
    uint16_t entry = 0;               ///< listing's ENTRY (if in the loaded range), else the load address
    std::string entrySymbol;          ///< a symbol of the listing, or an address as text (&, 0x or $ hex, else decimal)
};

struct LoadResult {
    bool ok = false;
    std::string error;
    uint16_t lo = 0, hi = 0;          ///< the loaded range, in `thread`'s address space
    uint16_t entry = 0;
    std::string callCommand;          ///< the command that runs it, e.g. "CALL &40C5"; empty: none
    int binding = 0;                  ///< the SourceMap binding of its listing (0 = no listing)
    std::vector<std::string> warnings;
};

/// The product's loader. It verifies the bound listing against memory
/// right away (`match` and `peek`: the debug targets' bank state and
/// side-effect-free reads, by thread).
using ProgramLoad = std::function<LoadResult(calcu::machine::Machine&, const LoadRequest&, SourceMap&,
                                             const BankMatch&, const CodePeek&)>;

} // namespace calcu::debugger
