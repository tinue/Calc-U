#include "debugger/BuildAndLoad.hpp"

#include <algorithm>
#include <utility>

#include "files/Files.hpp"
#include "formats/Number.hpp"

namespace calcu::debugger {

std::optional<std::vector<uint8_t>> requestBytes(const LoadRequest& request, std::string* error) {
    if (request.image) return request.image;
    std::string unread;
    std::optional<std::vector<uint8_t>> bytes = calcu::files::readBytes(calcu::files::toPath(request.bin), &unread);
    if (!bytes) *error = "can't read " + request.bin + ": " + unread;
    return bytes;
}

std::optional<Listing> requestListing(const ListingFormats& formats, const LoadRequest& request,
                                      std::vector<std::string>* warnings) {
    if (request.given) return request.given;
    if (request.listing.empty() && request.symbols.empty()) return std::nullopt;
    Listing listing;
    if (!loadListingWithSymbols(formats, request.listing, request.source, request.symbols, &listing, warnings))
        return std::nullopt;
    return listing;
}

std::optional<uint16_t> lowestAddress(const Listing& listing) {
    if (listing.lines.empty()) return std::nullopt;
    uint16_t lowest = listing.lines.front().addr;
    for (const ListingLine& l : listing.lines) lowest = std::min(lowest, l.addr);
    return lowest;
}

bool resolveEntry(const LoadRequest& request, const Listing* listing, std::optional<uint16_t> fileEntry,
                  LoadResult* result) {
    const auto symbol = [listing](const std::string& name) -> std::optional<uint16_t> {
        if (!listing) return std::nullopt;
        const auto it = listing->symbols.find(name);
        if (it == listing->symbols.end()) return std::nullopt;
        return it->second;
    };
    if (request.hasEntry) {
        result->entry = request.entry;
    } else if (!request.entrySymbol.empty()) {
        const auto parsed = calcu::formats::parseNumber(request.entrySymbol);
        if (const auto named = symbol(request.entrySymbol)) result->entry = *named;
        else if (parsed && *parsed >= 0 && *parsed <= 0xFFFF) result->entry = static_cast<uint16_t>(*parsed);
        else {
            result->error = "\"entry\": " + request.entrySymbol + " is neither a symbol of the listing nor an address";
            return false;
        }
    } else if (fileEntry) {
        result->entry = *fileEntry;
    } else if (const auto entry = symbol("ENTRY"); entry && *entry >= result->lo && *entry <= result->hi) {
        result->entry = *entry;
    } else {
        if (entry) result->warnings.push_back("ENTRY is outside the loaded range, so the program starts at its load address");
        result->entry = result->lo;
    }
    return true;
}

void bindListing(const LoadRequest& request, Listing listing, SourceMap& map, const BankMatch& match,
                 const CodePeek& peek, LoadResult* result) {
    const std::string& name = request.listing.empty() ? request.symbols.front() : request.listing;
    result->binding = map.addLoaded(request.thread, std::move(listing), request.key, result->lo, result->hi, name);
    const int bad = map.verify(result->binding, match, peek);
    if (bad > 0)
        result->warnings.push_back(std::to_string(bad) +
                                   " listing lines don't match the loaded bytes -- is the listing from this build?");
}

} // namespace calcu::debugger
