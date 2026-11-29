#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

// The numbers the debugger writes: the harness's replies and the
// debugger's text files (the watch log, the coverage) alike.

namespace calcu::debugger {

// `0x` and the lower-case hex digits of `bits` bits (at least one).
inline std::string hexOf(std::uint64_t v, int bits) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%0*llx", std::max(1, (bits + 3) / 4), static_cast<unsigned long long>(v));
    return buf;
}

// The bits an address of a space of `size` cells needs: the smallest
// multiple of 4 that holds size - 1.
inline int addressBits(std::uint64_t size) {
    int bits = 4;
    while (bits < 64 && size > 1 && (size - 1) >> bits) bits += 4;
    return bits;
}

} // namespace calcu::debugger
