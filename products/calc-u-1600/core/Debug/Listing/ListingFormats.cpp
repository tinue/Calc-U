#include "ListingFormats.hpp"

namespace debug {

const calcu::debugger::ListingFormats& listingFormats() {
    static const calcu::debugger::ListingFormats kFormats = {
        {"zasm", detectZasm, parseZasm},
        {"sdas", detectSdas, parseSdas},
    };
    return kFormats;
}

} // namespace debug
