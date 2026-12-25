#pragma once
#include <functional>
#include <string>
#include <vector>

#include "Board/Board1261.hpp"
#include "Debug/Inspect/Sc61860Inspector.hpp"

// The PC-1261's INSPECTOR views (Sc61860Inspector): its Pointers rows,
// Inventory, and the SC61860 View with the GOSUB stack. No banks, no gate
// array; the display RAM is two drivers 0800 apart. Facts from PC-1403-Ref
// PC-125x-126x/PC-1260-Memory-Map.md: rows its ROM references or the
// emulator showed.

namespace c1403 {

class Inspector1261 final : public Sc61860Inspector {
public:
    Inspector1261(const Board1261& board, const SystemRam& sys, std::function<Port11Plugs()> plugs);

private:
    std::vector<std::string> pointers() const override;
    std::vector<std::string> inventory() const override;
    std::vector<std::string> sc61860() const override;
    bool merged() const override { return mergedByPointers(); }
};

} // namespace c1403
