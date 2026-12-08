#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

// ── Assembler listings ───────────────────────────────────────────────────
//
// One parsed listing: every source line that produced bytes, with the file
// and line it came from, plus the symbols it defines. A table of formats
// (ListingFormats) recognises a listing and turns it into this model; the
// products read cuasm's debug info (debugger/CuasmListing).

namespace calcu::debugger {

struct ListingLine {
    uint16_t addr = 0;
    std::vector<uint8_t> bytes; ///< never empty: only lines that emit bytes are kept
    int file = 0;               ///< index into Listing::files
    int line = 0;               ///< 1-based line in that file
};

struct Listing {
    std::string format;               ///< "cuasm", "symbols", "rom-source"
    std::vector<std::string> files;   ///< absolute paths; [0] is the main source
    std::vector<ListingLine> lines;   ///< in listing order
    std::map<std::string, uint16_t> symbols; ///< labels and equates
    std::vector<std::string> warnings;       ///< non-fatal: unmatched lines, missing sources
};

/// Reads a text file as lines (without line terminators); false if it
/// can't be read. The default reads from disk; tests supply their own.
using SourceReader = std::function<bool(const std::string& path, std::vector<std::string>* lines)>;
SourceReader diskReader();

struct ListingInput {
    std::string path;                ///< the listing file (absolute or relative to cwd)
    std::vector<std::string> text;   ///< its lines
    std::string source;              ///< main source file if given (cuasm's debug info names its own)
    SourceReader reader;
};

struct ListingFormat {
    const char* name;
    bool (*detect)(const std::vector<std::string>& text);
    bool (*parse)(const ListingInput& in, Listing* out, std::string* error);
};

/// A product's formats, tried in order by loadListing().
using ListingFormats = std::vector<ListingFormat>;

/// Reads `path`, picks the format and parses it. `source` optionally names
/// the main source file.
bool loadListing(const ListingFormats& formats, const std::string& path, Listing* out, std::string* error,
                 const std::string& source = {}, SourceReader reader = diskReader());

/// A `.SYMBOLS:` table (lines of `HHHH name`) -- symbols only, no lines.
bool loadSymbolFile(const std::string& path, Listing* out, std::string* error, SourceReader reader = diskReader());

/// A listing (`listingPath` may be empty: symbols only) with the symbols
/// of `symbolFiles` merged in. Problems go to `warnings`, each naming its
/// file. False if nothing could be loaded (the listing, or with no listing
/// every symbol file, failed).
bool loadListingWithSymbols(const ListingFormats& formats, const std::string& listingPath, const std::string& source,
                            const std::vector<std::string>& symbolFiles, Listing* out,
                            std::vector<std::string>* warnings, SourceReader reader = diskReader());

// ── Shared helpers for the parsers ────────────────────────────────────────

/// Absolute, normalised form of `path`; relative paths resolve against
/// `baseDir` (or the cwd when empty).
std::string absolutePath(const std::string& path, const std::string& baseDir = {});
std::string directoryOf(const std::string& path);

/// Whitespace-collapsed, trimmed text.
std::string normalizeSourceText(const std::string& text);

} // namespace calcu::debugger
