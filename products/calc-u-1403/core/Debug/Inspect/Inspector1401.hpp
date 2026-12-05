#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Board1403/Board1401.hpp"
#include "Debug/Inspect/Inspector1403.hpp"
#include "debugger/Inspector.hpp"

// The PC-1401's and PC-1402's INSPECTOR views (the library's panel,
// debugger/Inspector.hpp), named as the PC-1403's where the machine has the
// same: the system RAM's pointers, what memory there is and where the
// SC61860 sees it with the GOSUB stack, the BASIC area, and hex dumps. No
// banks, no gate array, no small system RAM. Every value is read through
// the board's peek and the CPU's internal RAM, so a view has no side
// effects. Facts from PC-1403-Ref PC-140x/PC-140x-System-RAM.md and
// PC-1401-Memory-Map.md: rows the later ROM references or the emulator
// showed; what only the old-ROM book gives is left out.

namespace c1403 {

class Inspector1401 final : public calcu::debugger::InspectorViews {
public:
    Inspector1401(const Board1401& board, std::function<Port11Plugs()> plugs);

    std::vector<calcu::debugger::InspectorEntry> menu() const override;
    std::optional<std::vector<std::string>> view(const std::string& name) const override;

private:
    const Board1401& board_;
    std::uint16_t base_;   // the RAM base: 3800 or 2000
    std::function<Port11Plugs()> plugs_;

    std::uint8_t peek(std::uint32_t a) const { return board_.peek(static_cast<std::uint16_t>(a)); }
    std::uint16_t word(std::uint32_t a) const { return static_cast<std::uint16_t>(peek(a) | peek(a + 1) << 8); }
    // 46E1, 46E3 and 46FC in the order the ROM keeps them.
    bool pointersValid() const;

    std::vector<std::string> pointers() const;
    std::vector<std::string> inventory() const;
    std::vector<std::string> sc61860() const;
    std::vector<std::string> basicArea() const;
    std::vector<std::string> dump(const std::string& title, std::uint32_t lo, std::uint32_t hi) const;
};

} // namespace c1403
