#pragma once
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "../../Connector/ExpansionCard.hpp"
#include "../../Connector/SystemBusCard.hpp"
#include "Inspector.hpp"
#include "formats/HexDump.hpp"
#include "formats/TextFormat.hpp"
#include "formats/TextTable.hpp"

// ── What the PC-1500 and PC-1600 views share ─────────────────────────────
// The text pieces every product's views use are the library's
// (formats/TextFormat, TextTable, HexDump); these are the Sharp machines'.
namespace inspect {

using calcu::formats::addNote;
using calcu::formats::bits;
using calcu::formats::decodeOnOff;
using calcu::formats::displayWidth;
using calcu::formats::fmt;
using calcu::formats::hexDump;
using calcu::formats::joinDots;
using calcu::formats::padTo;
using calcu::formats::range;
using calcu::formats::Run;
using calcu::formats::scan;
using calcu::formats::sizeLabel;
using calcu::formats::TextTable;
using calcu::formats::titled;

inline const char* kindName(CardMemory::Kind k) {
    switch (k) {
        case CardMemory::Kind::Rom: return "ROM";
        case CardMemory::Kind::Ram: return "RAM";
        case CardMemory::Kind::Flash: return "flash";
        case CardMemory::Kind::Mixed: return "mixed";
    }
    return "?";
}

/// A card's name as the views print it: "card" for one without a name.
inline std::string cardName(const CardBase& card) {
    std::string name = card.moduleName();
    return name.empty() ? "card" : name;
}

/// Where a 60-pin card answers in the LH5801 / LH5803 ROM window 8000H-BFFFH,
/// found by offering it a read of each 8K half at every PU/PV: "8000–9FFF",
/// with " (PV=n)" when it answers at one PV only. `pins(addr, pu, pv)` builds
/// the host's contacts for an ME0 read.
template <class Pins>
std::vector<std::string> romWindowSeenAt(const SystemBusCard& card, Pins pins) {
    std::vector<std::string> where;
    for (uint16_t base : {uint16_t(0x8000), uint16_t(0xA000)}) {
        bool pvHit[2] = {false, false};
        for (int pv = 0; pv < 2; ++pv)
            for (int pu = 0; pu < 2; ++pu) {
                uint8_t v;
                if (card.respondsToRead(pins(base, pu != 0, pv != 0), v)) pvHit[pv] = true;
            }
        if (!pvHit[0] && !pvHit[1]) continue;
        where.push_back(range(base, base + 0x1FFFu) + (pvHit[0] != pvHit[1] ? fmt(" (PV=%d)", pvHit[1] ? 1 : 0) : ""));
    }
    return where;
}

/// A view's lines under its "── title ──" line.
inline std::vector<std::string> titled(View v, bool pc1500, std::vector<std::string> body) {
    return calcu::formats::titled(viewTitle(v, pc1500), std::move(body));
}

}  // namespace inspect
