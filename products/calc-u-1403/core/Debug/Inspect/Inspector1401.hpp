#pragma once
#include <functional>
#include <string>
#include <vector>

#include "Board1403/Board1401.hpp"
#include "Debug/Inspect/Sc61860Inspector.hpp"

// The PC-1401's and PC-1402's INSPECTOR views (Sc61860Inspector): their
// Pointers rows, Inventory, and the SC61860 View with the GOSUB stack. No
// banks, no gate array, no small system RAM. Facts from PC-1403-Ref
// PC-140x/PC-140x-System-RAM.md and PC-1401-Memory-Map.md: rows the later
// ROM references or the emulator showed; what only the old-ROM book gives
// is left out.

namespace c1403 {

class Inspector1401 final : public Sc61860Inspector {
public:
    // `ramStart`: 3800 or 2000; `sys`: the PC-1401's system RAM.
    Inspector1401(const Board1401& board, std::uint16_t ramStart, const SystemRam& sys,
                  std::function<Port11Plugs()> plugs);

private:
    std::vector<std::string> pointers() const override;
    std::vector<std::string> inventory() const override;
    std::vector<std::string> sc61860() const override;
};

} // namespace c1403
