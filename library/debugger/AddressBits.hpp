#pragma once

#include <array>
#include <cstdint>

// A 64K-bit address map: one bit test per lookup, so a CPU can check every
// instruction or access against it. Shared by the PC breakpoints
// (BreakpointSet) and the memory watches (WatchSet).

namespace calcu::debugger {

class AddressBits {
public:
    void add(std::uint16_t addr) { m_bits[addr >> 6] |= bit(addr); }
    /// Inclusive; nothing when lo > hi.
    void addRange(std::uint16_t lo, std::uint16_t hi) {
        for (std::uint32_t a = lo; a <= hi; a++) add(std::uint16_t(a));
    }
    void remove(std::uint16_t addr) { m_bits[addr >> 6] &= ~bit(addr); }
    void clear() { m_bits.fill(0); }
    bool contains(std::uint16_t addr) const { return (m_bits[addr >> 6] & bit(addr)) != 0; }

private:
    static std::uint64_t bit(std::uint16_t addr) { return std::uint64_t(1) << (addr & 63); }

    std::array<std::uint64_t, 1024> m_bits{};
};

} // namespace calcu::debugger
