#pragma once
#include <cstddef>
#include <cstdint>

#include "machine/Capability.hpp"
#include "sharpdx/SharpDx.hpp"

// The program loaders' memory: what they read and write of a PC-1403,
// PC-1403H, PC-1401 or PC-1402, and nothing more (capability kind
// c1403.program-memory, owner the CPU). The loaders
// (Program/ProgramLoader.hpp) name no machine class.

namespace c1403 {

// Where the ROM keeps the BASIC pointers and the password (PC-1403-Ref
// PC-140x/PC-140x-System-RAM.md). Pointers are 2 bytes, low byte first.
struct SystemRam {
    std::uint16_t basicStart;      // -> the FF start marker
    std::uint16_t basicEnd;        // -> the FF end marker
    std::uint16_t mergeStart;      // MERGE's start pointer; 0: there is none
    std::uint16_t variables;       // -> the lowest variable; BASIC stays below it
    std::uint16_t password;        // F5, then up to 7 characters, 00 after them
    std::uint16_t passwordFlags;   // bit kPasswordOn set while the password is on
    std::uint16_t basicOffset;     // the empty program's start, from the RAM's start
    static constexpr std::uint8_t kPasswordOn = 0x20;
};

// The PC-1403 and PC-1403H: the system RAM at the top of the address space;
// RAM base + 00..2F holds the ROM's copies of its system variables.
inline constexpr SystemRam kPc1403SystemRam{0xFF01, 0xFF03, 0xFF05, 0xFF07, 0xFF09, 0xFF14, 0x30};
// The PC-1401 and PC-1402: the system area 46A0-47FF; no MERGE.
inline constexpr SystemRam kPc1401SystemRam{0x46E1, 0x46E3, 0, 0x46FC, 0x46C0, 0x46D9, 0};

// Whose BASIC: the keywords and characters libsharpdx tokenizes with, and
// the name messages give the machine.
struct BasicDialect {
    SdeDevice device;
    const char* machine;
};
inline constexpr BasicDialect kPc1403Basic{SDE_DEVICE_PC1403, "PC-1403"};
// The PC-1402 has the PC-1401's ROMs.
inline constexpr BasicDialect kPc1401Basic{SDE_DEVICE_PC1401, "PC-1401"};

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

    // The RAM: [ramStart(), ramEnd()). The 8 KB of the PC-1403 also answer
    // below E000 (images), which a loader does not write to.
    virtual std::uint16_t ramStart() const = 0;
    virtual std::uint32_t ramEnd() const = 0;
    virtual const SystemRam& systemRam() const = 0;
    virtual const BasicDialect& basic() const = 0;
    // Reads as the CPU sees memory now; no effect on the machine.
    virtual std::uint8_t peek(std::uint16_t address) const = 0;
    virtual Write write(std::uint16_t address, const std::uint8_t* data, std::size_t size) = 0;
};

} // namespace c1403
