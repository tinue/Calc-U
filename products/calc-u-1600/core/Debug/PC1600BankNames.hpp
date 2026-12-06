#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "machine/DebugTarget.hpp"

namespace sharp {

// The PC-1600's page B bank 3 is one ROM chip with two halves, port 3DH
// bit 2 selecting 3a (=1, P1-B3) or 3b (=0, the hidden P1-B3B): named
// banks whose vertical bank is that bit (0 3a, 1 3b).
inline const std::vector<calcu::machine::NamedBank> kPc1600PageBHalves{{"3a", 3, 0}, {"3b", 3, 1}};

// Page B's bank as the debugger writes it: bank 3 by its half.
inline std::string pc1600PageBBankName(std::uint32_t bank, bool hiddenBasicRom) {
    for (const calcu::machine::NamedBank& n : kPc1600PageBHalves)
        if (n.bank == bank && n.vbank == (hiddenBasicRom ? 1u : 0u)) return n.name;
    return std::to_string(bank);
}

} // namespace sharp
