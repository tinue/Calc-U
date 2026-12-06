// The tests' lookup of a listing's line by its address.
#pragma once

#include <cstdint>

#include "debugger/Listing.hpp"

namespace calcu::debugger::test {

// The first line at `addr`, or null.
inline const ListingLine* lineAt(const Listing& l, std::uint16_t addr) {
    for (const ListingLine& line : l.lines)
        if (line.addr == addr) return &line;
    return nullptr;
}

} // namespace calcu::debugger::test
