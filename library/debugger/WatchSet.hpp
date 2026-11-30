#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "debugger/AddressBits.hpp"

// Data breakpoints (memory watches) of one CPU.
//
// A CPU holding a non-null WatchSet* checks every *data* access of an
// instruction against it (operand reads and writes, stack pushes and pops,
// vector-table reads) but never its opcode and operand fetches. A hit only
// latches: the instruction completes and the machine stops after it. Owned
// by the debugger; a CPU with no watches holds nullptr and pays one pointer
// test per access, one with watches a bit test (a 64K-bit map per space and
// access kind in use). The spaces are the CPU's own, numbered from 0; how
// many it has is given at construction, and the product says what each one is.

namespace calcu::debugger {

class WatchSet {
public:
    struct Hit {
        std::uint16_t addr = 0;
        std::uint8_t  value = 0;   ///< the byte read, or the byte written
        bool          write = false;
        std::uint8_t  space = 0;
    };
    struct Watch {
        std::uint16_t lo = 0, hi = 0;   ///< inclusive range
        std::uint8_t  space = 0;
        bool          read = false, write = false;
    };

    explicit WatchSet(std::uint8_t spaces) : m_bits(spaces) {}

    std::uint8_t spaces() const { return static_cast<std::uint8_t>(m_bits.size()); }

    void clear() {
        m_watches.clear();
        for (auto& perSpace : m_bits)
            for (auto& map : perSpace) map.reset();
    }
    /// A range with lo > hi (one that wrapped past FFFF), or in a space the
    /// set does not have, never matches.
    void add(const Watch& w) {
        m_watches.push_back(w);
        if (w.space >= m_bits.size() || w.lo > w.hi) return;
        for (int write = 0; write < 2; write++) {
            if (!(write ? w.write : w.read)) continue;
            std::unique_ptr<AddressBits>& map = m_bits[w.space][static_cast<std::size_t>(write)];
            if (!map) map = std::make_unique<AddressBits>();
            map->addRange(w.lo, w.hi);
        }
    }
    bool empty() const { return m_watches.empty(); }
    const std::vector<Watch>& watches() const { return m_watches; }

    /// Latches the first hit until consumeHit(); later hits in the same
    /// instruction are ignored.
    void check(std::uint16_t addr, std::uint8_t value, bool write, std::uint8_t space) {
        if (m_hitPending || space >= m_bits.size()) return;
        const AddressBits* map = m_bits[space][write ? 1 : 0].get();
        if (!map || !map->contains(addr)) return;
        m_hit = {addr, value, write, space};
        m_hitPending = true;
    }
    bool hitPending() const { return m_hitPending; }
    Hit consumeHit() {
        m_hitPending = false;
        return m_hit;
    }

private:
    std::vector<Watch> m_watches;
    std::vector<std::array<std::unique_ptr<AddressBits>, 2>> m_bits;   // [space][write]; null while no watch needs it
    Hit m_hit;
    bool m_hitPending = false;
};

} // namespace calcu::debugger
