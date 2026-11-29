#pragma once

#include <cstdint>

#include "debugger/AddressBits.hpp"

// The PC breakpoints of one CPU: a 64K-bit map, so the per-instruction check
// is one bit test. Single-threaded: the debugger edits it from the thread
// that runs the machine, between steps.

namespace calcu::debugger {

class BreakpointSet {
public:
    void add(std::uint16_t addr) { m_bits.add(addr); }
    void remove(std::uint16_t addr) { m_bits.remove(addr); }
    void clear() { m_bits.clear(); }
    bool contains(std::uint16_t addr) const { return m_bits.contains(addr); }

    /// True (and latches a hit for consumeHit()) if `pc` is a breakpoint.
    bool check(std::uint16_t pc) {
        if (!contains(pc)) return false;
        m_hit = true;
        return true;
    }
    /// Returns true once per hit.
    bool consumeHit() {
        const bool hit = m_hit;
        m_hit = false;
        return hit;
    }
    void clearHit() { m_hit = false; }

private:
    AddressBits m_bits;
    bool m_hit = false;
};

} // namespace calcu::debugger
