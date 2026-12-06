#pragma once
#include <functional>
#include <string>
#include <vector>

#include "Board1403/Board1403.hpp"
#include "Debug/Inspect/Sc61860Inspector.hpp"

// The PC-1403's and PC-1403H's INSPECTOR views (Sc61860Inspector): their
// Pointers rows with the interpreter's internal RAM and the 11-pin port's,
// Inventory with the ROM banks and the drives, and the SC61860 View with
// the gate array's latches and the far call's bank stack. Facts from
// PC-1403-Ref PC-140x/PC-140x-System-RAM.md and PC-1403-Memory-Map.md; what
// the Ref leaves unverified is left out.

namespace c1403 {

class Inspector1403 final : public Sc61860Inspector {
public:
    // `ramStart`: 8000 (PC-1403H) or E000 (PC-1403); `sys`: their system RAM.
    Inspector1403(const Board1403& board, std::uint16_t ramStart, const SystemRam& sys,
                  std::function<Port11Plugs()> plugs);

private:
    const Board1403& boardB_;
    std::vector<std::string> pointers() const override;
    std::vector<std::string> inventory() const override;
    std::vector<std::string> sc61860() const override;
    bool merged() const override;
};

} // namespace c1403
