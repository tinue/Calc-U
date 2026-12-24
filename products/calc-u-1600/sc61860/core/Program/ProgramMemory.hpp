#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "machine/Capability.hpp"
#include "sharpdx/SharpDx.hpp"

// The program loaders' memory: what they read and write of a PC-1403,
// PC-1403H or another SC61860 model, and nothing more (capability kind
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

// The PC-1403, PC-1403H and PC-1460: the system RAM at the top of the address space;
// RAM base + 00..2F holds the ROM's copies of its system variables.
inline constexpr SystemRam kPc1403SystemRam{0xFF01, 0xFF03, 0xFF05, 0xFF07, 0xFF09, 0xFF14, 0x30};
// The PC-1401, PC-1402 and PC-1421: the system area 46A0-47FF; no MERGE.
inline constexpr SystemRam kPc1401SystemRam{0x46E1, 0x46E3, 0, 0x46FC, 0x46C0, 0x46D9, 0};
// The PC-1360: the system cells at the top of the card that holds them
// (PC-1403-Ref PC-1350-1360/PC-1360-Memory-Map.md), the password flag FFEA
// b5 [ROM:pc1360/B2-1360.rom@504A]; the card's 48-byte header before BASIC.
inline constexpr SystemRam kPc1360SystemRam{0xFFD7, 0xFFD9, 0xFFDB, 0xFFDD, 0xFFDF, 0xFFEA, 0x30};

// The PC-1261: the system area 6600-67FF (PC-1403-Ref
// PC-125x-126x/PC-1260-Memory-Map.md); the 128 bytes of the easy simulation
// programs before BASIC. 6619: the start of the program MERGE left editable.
inline constexpr SystemRam kPc1261SystemRam{0x66E1, 0x66E3, 0x6619, 0x66FC, 0x6640, 0x66D9, 0x80};

// The PC-1350: the system cells in its own RAM (PC-1403-Ref
// PC-1350-1360/PC-1350-Memory-Map.md), copied to the 48-byte header before
// BASIC, at the start of the card or of its own RAM.
inline constexpr SystemRam kPc1350SystemRam{0x6F01, 0x6F03, 0x6F05, 0x6F07, 0x6F09, 0x6F14, 0x30};

// Whose BASIC: the keywords and characters libsharpdx tokenizes with, the
// name messages give the machine, and what of the machine's own BASIC
// libsharpdx does not know: its keywords, and the abbreviations (the
// letters before the dot) its ROM reads as one of them. A listing using one
// is refused, not stored as something else. Without a `device` libsharpdx
// does not know the machine's BASIC: listings and BASIC tape images are
// refused, tokenized program lines are taken as they are.
struct BasicDialect {
    std::optional<SdeDevice> device;
    const char* machine;
    std::span<const char* const> unknownKeywords = {};
    std::span<const char* const> unknownAbbreviations = {};
};
inline constexpr BasicDialect kPc1403Basic{SDE_DEVICE_PC1403, "PC-1403"};
// The PC-1402 has the PC-1401's ROMs.
inline constexpr BasicDialect kPc1401Basic{SDE_DEVICE_PC1401, "PC-1401"};
// The PC-1421 has the PC-1401's keywords at the same codes (81-B7, C0-E4)
// and its financial ones in codes the PC-1401 leaves free (PC-1403-Ref
// Shared/data/tokens-pc1421.csv): the PC-1401's tokenizer, without them.
// Longest first, so that DAYSII is named rather than DAYSI.
inline constexpr const char* kPc1421FinancialKeywords[] = {
    "BGNOFF", "DAYSII", "BGNON", "DAYSI", "ERASE", "SINTE", "AMRT", "COMP", "INTE", "SPRN", "ACC", "APR", "BAL",
    "CFI",    "CST",    "EFF",   "FIN",   "IRR",   "MAR",   "MDF",  "NPV",  "PMT",  "PRN",  "SEL", "FV",  "MU",
    "NI",     "PV"};
// The prefixes whose first keyword in its table [ROM:pc1421/bas-1421.rom@C0CF]
// is a financial one: SI. is SINTE there, not SIN.
inline constexpr const char* kPc1421FinancialAbbreviations[] = {
    "AM",  "AMR", "AP",  "BA",   "BG", "BGN", "BGNO", "BGNOF", "CF", "COM", "DAY", "DAYS", "EF",  "ER", "ERA",
    "ERAS", "FI", "INT", "IR",   "MA", "MD",  "NP",   "PM",    "SE", "SI",  "SIN", "SINT", "SP",  "SPR"};
inline constexpr BasicDialect kPc1421Basic{SDE_DEVICE_PC1401, "PC-1421", kPc1421FinancialKeywords,
                                           kPc1421FinancialAbbreviations};
// The PC-1360 (the export model): its two-byte keywords (FE xx).
inline constexpr BasicDialect kPc1360Basic{SDE_DEVICE_PC1360, "PC-1360"};
inline constexpr BasicDialect kPc1350Basic{SDE_DEVICE_PC1350, "PC-1350"};
// Their keywords are neither the PC-1401's nor the PC-1403's.
inline constexpr BasicDialect kPc1261Basic{std::nullopt, "PC-1261"};
inline constexpr BasicDialect kPc1460Basic{std::nullopt, "PC-1460"};
// Why a listing of `b`'s machine is not made or read.
inline std::string noDialect(const BasicDialect& b) {
    return "Calc-U-1600 cannot convert BASIC listings of the " + std::string(b.machine) + " yet";
}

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
    // below E000 (images), which a loader does not write to; the PC-1360's
    // and the PC-1460's are the cards as the CPU reaches them now, the PC-1350's
    // its card and its own above it.
    virtual std::uint16_t ramStart() const = 0;
    virtual std::uint32_t ramEnd() const = 0;
    virtual const SystemRam& systemRam() const = 0;
    virtual const BasicDialect& basic() const = 0;
    // Reads as the CPU sees memory now; no effect on the machine.
    virtual std::uint8_t peek(std::uint16_t address) const = 0;
    virtual Write write(std::uint16_t address, const std::uint8_t* data, std::size_t size) = 0;
};

} // namespace c1403
