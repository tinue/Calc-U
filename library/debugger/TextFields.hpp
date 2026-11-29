#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

// The numbers of the debugger's text files (the watch log, the coverage),
// written as the harness writes them.

namespace calcu::debugger {

// `0x` and at least `digits` lower-case hex digits.
inline std::string hexField(std::uint64_t v, int digits) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%0*llx", std::max(1, digits), static_cast<unsigned long long>(v));
    return buf;
}

// The digits of an address of a space of `size` cells: those of the
// smallest multiple of 4 bits that holds size - 1.
inline int addressDigits(std::uint64_t size) {
    int bits = 4;
    while (bits < 64 && size > 1 && (size - 1) >> bits) bits += 4;
    return bits / 4;
}

} // namespace calcu::debugger
