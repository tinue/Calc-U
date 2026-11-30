#pragma once
#include <cstddef>
#include <cstdint>

#include "machine/Capability.hpp"

// The program loaders' memory: what they read and write of a PC-1403 or
// PC-1403H, and nothing more (capability kind c1403.program-memory, owner
// the CPU). The loaders (Program/ProgramLoader.hpp) name no machine class.

namespace c1403 {

class ProgramMemory : public calcu::machine::Capability {
public:
    static constexpr calcu::machine::KindId kKind{"c1403.program-memory"};
    calcu::machine::KindId kind() const override { return kKind; }

    // All or nothing: `stored` false means nothing was written, and
    // `firstMiss` is the first address of the range that is not RAM.
    struct Write {
        bool stored = false;
        std::uint32_t firstMiss = 0;
    };

    // The RAM: [ramStart(), 0xFFFF]. The 8 KB of the PC-1403 also answer
    // below E000 (images), which a loader does not write to.
    virtual std::uint16_t ramStart() const = 0;
    // Reads as the CPU sees memory now; no effect on the machine.
    virtual std::uint8_t peek(std::uint16_t address) const = 0;
    virtual Write write(std::uint16_t address, const std::uint8_t* data, std::size_t size) = 0;
};

} // namespace c1403
