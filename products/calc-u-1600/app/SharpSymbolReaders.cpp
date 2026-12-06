#include "app/SharpSymbolReaders.hpp"

#include "Debug/Listing/ListingFormats.hpp"
#include "debugger/ListingSymbolReaders.hpp"

namespace cu1600 {

std::vector<const calcu::debugger::SymbolReader*> sharpSymbolReaders() {
    static const calcu::debugger::ListingSymbolReaders kReaders(debug::listingFormats());
    return kReaders.readers();
}

} // namespace cu1600
