#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "debugger/Listing.hpp"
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
// knows which listing belongs to which bytes. The steps every loader
// shares (the listing, the entry, the binding) are below; a loader itself
// only reads the file and writes it to memory.

namespace calcu::debugger {

struct LoadRequest {
    std::string bin;                  ///< the program, in a format the product's loader reads
    /// The program's bytes in memory (DAP `debugInfo`): read instead of `bin`,
    /// which then only names it in messages.
    std::optional<std::vector<uint8_t>> image;
    /// Its listing, already read (with `image`): taken instead of `listing`
    /// and `symbols`, which then only name it.
    std::optional<Listing> given;
    std::string listing;              ///< its listing; empty = none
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
    std::optional<ListingProgram> program; ///< the listing's start metadata (cuasm's `.entry`, `.usage`, `.breakpoint`)
};

/// The product's loader. It verifies the bound listing against memory
/// right away (`match` and `peek`: the debug targets' bank state and
/// side-effect-free reads, by thread).
using ProgramLoad = std::function<LoadResult(calcu::machine::Machine&, const LoadRequest&, SourceMap&,
                                             const BankMatch&, const CodePeek&)>;

/// The request's program: `image`, else the file `bin` read; none with
/// `*error` ("can't read …") when it could not be read.
std::optional<std::vector<uint8_t>> requestBytes(const LoadRequest& request, std::string* error);

/// The request's listing with its symbol files merged in; none when the
/// request names neither, or nothing could be read. Problems go to
/// `warnings`.
std::optional<Listing> requestListing(const LoadRequest& request, std::vector<std::string>* warnings);

/// The lowest address of the listing's lines (the source's ORG), where
/// code without an address of its own goes, so one launch configuration
/// serves any program; none without lines.
std::optional<uint16_t> lowestAddress(const Listing& listing);

/// Sets `result->entry` for the program loaded to `result->lo`..`hi`: the
/// request's (an address, or a symbol of the listing -- a name the listing
/// defines wins over reading it as a number), else `fileEntry` (what the
/// file says), else the listing's ENTRY if it lies in the loaded range,
/// else the load address. False with `result->error` if the request's
/// entry is neither. It also takes the listing's start metadata
/// (`result->program`).
bool resolveEntry(const LoadRequest& request, const Listing* listing, std::optional<uint16_t> fileEntry,
                  LoadResult* result);

/// Binds `listing` (and symbols alone too) to the loaded range, replacing
/// whatever an earlier load of that range brought, and verifies it against
/// memory: lines that don't match become a warning.
void bindListing(const LoadRequest& request, Listing listing, SourceMap& map, const BankMatch& match,
                 const CodePeek& peek, LoadResult* result);

} // namespace calcu::debugger
