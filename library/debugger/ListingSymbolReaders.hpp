#pragma once
#include <memory>
#include <vector>

#include "debugger/Listing.hpp"
#include "debugger/Symbols.hpp"

// ── Symbols of a product's listings ─────────────────────────────────────
//
// The symbol readers of listing formats: one for a `.SYMBOLS:` table, then
// one per format, each taking the files the first matching format detects
// (a table wins over every format). They read the labels and equates of
// the file as the harness's `symbols` took it.

namespace calcu::debugger {

class ListingSymbolReaders {
public:
    explicit ListingSymbolReaders(ListingFormats formats);
    ~ListingSymbolReaders();
    ListingSymbolReaders(const ListingSymbolReaders&) = delete;
    ListingSymbolReaders& operator=(const ListingSymbolReaders&) = delete;

    /// The readers, alive as long as this.
    std::vector<const SymbolReader*> readers() const;

private:
    class Reader;
    ListingFormats formats_;
    std::vector<std::unique_ptr<Reader>> readers_;
};

/// The readers of every product: a `.SYMBOLS:` table, cuasm's debug info
/// (debugger/CuasmListing's listingFormats()).
std::vector<const SymbolReader*> listingSymbolReaders();

} // namespace calcu::debugger
