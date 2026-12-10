#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

// ── Assembler listings ───────────────────────────────────────────────────
//
// One parsed listing: every source line that produced bytes, with the file
// and line it came from, plus the symbols it defines. A listing is cuasm's
// debug info (debugger/CuasmListing).

namespace calcu::debugger {

struct ListingLine {
    uint16_t addr = 0;
    std::vector<uint8_t> bytes; ///< never empty: only lines that emit bytes are kept
    int file = 0;               ///< index into Listing::files
    int line = 0;               ///< 1-based line in that file
};

/// What a cuasm record says about starting the program (its `.entry`,
/// `.usage` and `.breakpoint`); a record from before these fields has none.
struct ListingProgram {
    bool hasEntry = false;                 ///< the source gives `.entry`
    std::vector<std::string> usage;        ///< the `.usage` lines, values filled in
    std::vector<uint16_t> breakpoints;     ///< the `.breakpoint` addresses, in source order
};

struct Listing {
    std::string format;               ///< "cuasm", "symbols", "rom-source"
    std::vector<std::string> files;   ///< absolute paths; [0] is the main source
    std::vector<ListingLine> lines;   ///< in listing order
    std::map<std::string, uint16_t> symbols; ///< labels and equates
    std::vector<std::string> warnings;       ///< non-fatal (lines of several banks)
    std::optional<ListingProgram> program;   ///< a cuasm record's start metadata, if it has it
};

/// Reads a text file as lines (without line terminators); false if it
/// can't be read. The default reads from disk; tests supply their own.
using SourceReader = std::function<bool(const std::string& path, std::vector<std::string>* lines)>;
SourceReader diskReader();

/// Reads `path` (absolute or relative to the cwd), cuasm's debug info, and
/// parses it.
bool loadListing(const std::string& path, Listing* out, std::string* error, SourceReader reader = diskReader());

/// A `.SYMBOLS:` table (lines of `HHHH name`) -- symbols only, no lines.
bool loadSymbolFile(const std::string& path, Listing* out, std::string* error, SourceReader reader = diskReader());

/// A listing (`listingPath` may be empty: symbols only) with the symbols
/// of `symbolFiles` merged in. Problems go to `warnings`, each naming its
/// file. False if nothing could be loaded (the listing, or with no listing
/// every symbol file, failed).
bool loadListingWithSymbols(const std::string& listingPath, const std::vector<std::string>& symbolFiles, Listing* out,
                            std::vector<std::string>* warnings, SourceReader reader = diskReader());

// ── Shared helpers for the parsers ────────────────────────────────────────

/// Absolute, normalised form of `path`; relative paths resolve against
/// `baseDir` (or the cwd when empty).
std::string absolutePath(const std::string& path, const std::string& baseDir = {});
std::string directoryOf(const std::string& path);

/// Whitespace-collapsed, trimmed text.
std::string normalizeSourceText(const std::string& text);

} // namespace calcu::debugger
