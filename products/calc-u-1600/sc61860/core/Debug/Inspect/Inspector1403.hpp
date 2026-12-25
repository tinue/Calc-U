#pragma once
#include <functional>
#include <string>
#include <vector>

#include "Board/Board.hpp"
#include "Debug/Inspect/Sc61860Inspector.hpp"

// The PC-1403's, PC-1403H's and PC-1460's INSPECTOR views (Sc61860Inspector): their
// Pointers rows with the interpreter's internal RAM and the 11-pin port's,
// Inventory with the ROM banks and the drives, and the SC61860 View with
// the gate array's latches and the far call's bank stack. Facts from
// PC-1403-Ref PC-140x/PC-140x-System-RAM.md and PC-1403-Memory-Map.md; what
// the Ref leaves unverified is left out. The PC-1460's ROM keeps everything at
// the same addresses (PC-1403-ROM disasm/pc1460); its RAM is its card.

namespace c1403 {

class Inspector1403 final : public Sc61860Inspector {
public:
    // `cpu`: the processor's name; `ramStart`: 8000 (PC-1403H) or E000
    // (PC-1403), the PC-1460's largest card; `sys`: their system RAM.
    Inspector1403(const Board& board, const char* cpu, std::uint16_t ramStart, const SystemRam& sys,
                  std::function<Port11Plugs()> plugs);

private:
    const Board& board1403_;
    const char* const cpu_;
    bool hasCardSlot() const { return board1403_.cards().slotCount() > 0; }
    bool ramThere() const override { return board1403_.ram(0xFFFF); }
    std::uint32_t ramStart() const override { return hasCardSlot() ? board1403_.cards().cardsStart() : base_; }
    // "RAM", the PC-1460's "RAM card".
    const char* ramName() const { return hasCardSlot() ? "RAM card" : "RAM"; }
    std::string images() const;
    std::vector<std::string> pointers() const override;
    std::vector<std::string> inventory() const override;
    std::vector<std::string> sc61860() const override;
    bool merged() const override;
};

} // namespace c1403
