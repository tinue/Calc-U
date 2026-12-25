#pragma once
#include <functional>
#include <string>
#include <vector>

#include "Board/Board1350.hpp"
#include "Debug/Inspect/Sc61860Inspector.hpp"

// The PC-1350's and PC-1350J's INSPECTOR views (Sc61860Inspector). BASIC
// starts on the RAM card, or in the machine's own RAM without one; with
// MEM "C" program and variables end with the card. No banks. Facts from
// PC-1403-Ref PC-1350-1360/PC-1350-Memory-Map.md and the commented ROM
// (PC-1403-ROM disasm/pc1350).

namespace c1403 {

class Inspector1350 final : public Sc61860Inspector {
public:
    // `sys`: the PC-1350's system RAM.
    Inspector1350(const Board1350& board, const SystemRam& sys, std::function<Port11Plugs()> plugs);

private:
    const Board1350& board1350_;
    std::uint32_t ramStart() const override { return board1350_.cardsStart(); }
    std::uint32_t variablesEnd() const override;
    std::vector<std::string> pointers() const override;
    std::vector<std::string> inventory() const override;
    std::vector<std::string> sc61860() const override;
    bool merged() const override { return mergedByPointers(); }
};

} // namespace c1403
