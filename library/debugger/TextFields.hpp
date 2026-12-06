#pragma once
#include "machine/DebugTarget.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

// The numbers the debugger writes: the harness's replies, the debugger's
// text files (the watch log, the coverage) and the DAP's text alike; and
// the small text helpers of the files it reads.

namespace calcu::debugger {

// `0x` and the lower-case hex digits of `bits` bits (at least one).
inline std::string hexOf(std::uint64_t v, int bits) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%0*llx", std::max(1, (bits + 3) / 4), static_cast<unsigned long long>(v));
    return buf;
}

// `n` upper-case hex digits, no prefix ("0A3F"), as listings and
// disassemblies write them.
inline std::string hexDigits(std::uint64_t v, int n) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%0*llX", n, static_cast<unsigned long long>(v));
    return buf;
}

// The value of a hex digit, either case; -1 for any other character.
inline int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// `s` without leading and trailing white space.
inline std::string trimmed(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) a++;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) b--;
    return s.substr(a, b - a);
}

// The bits an address of a space of `size` cells needs: the smallest
// multiple of 4 that holds size - 1.
inline int addressBits(std::uint64_t size) {
    int bits = 4;
    while (bits < 64 && size > 1 && (size - 1) >> bits) bits += 4;
    return bits;
}

// The named bank of the window of `space` that holds `address` which
// stands for that bank and vertical bank; null where none does.
inline const machine::NamedBank* namedBankAt(const machine::SpaceInfo* space, std::uint64_t address, std::uint32_t bank,
                                             std::optional<std::uint32_t> vbank) {
    if (!space || !vbank) return nullptr;
    for (const machine::BankWindow& w : space->banked) {
        if (address - w.first >= w.count) continue;
        for (const machine::NamedBank& n : w.named)
            if (n.bank == bank && n.vbank == *vbank) return &n;
    }
    return nullptr;
}

// A bank as the debugger's text files write it (the watch log, the
// coverage), in the target's own terms: a window's named bank by its name
// ("3a"), else the number with at least 2 digits, a vertical bank after a
// slash ("0x02/0x05"); `space` is the space of `address`.
inline std::string bankText(const machine::SpaceInfo* space, std::uint64_t address, std::uint32_t bank,
                            std::optional<std::uint32_t> vbank) {
    if (const machine::NamedBank* n = namedBankAt(space, address, bank, vbank)) return n->name;
    return hexOf(bank, 8) + (vbank ? "/" + hexOf(*vbank, 8) : std::string());
}

} // namespace calcu::debugger
