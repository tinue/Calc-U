#include "ListingFormats.hpp"

#include "debugger/CuasmListing.hpp"

namespace debug {

const calcu::debugger::ListingFormats& listingFormats() {
    static const calcu::debugger::ListingFormats kFormats = {
        calcu::debugger::kCuasmListing,
        {"zasm", detectZasm, parseZasm},
        {"sdas", detectSdas, parseSdas},
    };
    return kFormats;
}

} // namespace debug
