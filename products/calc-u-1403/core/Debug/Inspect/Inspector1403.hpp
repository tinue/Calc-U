#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Board1403/Board1403.hpp"
#include "debugger/Inspector.hpp"

// The PC-1403's INSPECTOR views (the library's panel, debugger/Inspector.hpp):
// the system RAM's pointers, what memory there is and where the SC61860 sees
// it, the BASIC area, and hex dumps. Every value is read through the board's
// peek and the CPU's internal RAM, so a view has no side effects. Facts from
// PC-1403-Ref PC-140x/PC-140x-System-RAM.md and PC-1403-Memory-Map.md; what
// the Ref leaves unverified is left out.

namespace c1403 {

// What is plugged into the 11-pin port, as the views name it.
struct Port11Plugs {
    bool printer = false;   // the CE-126P
    bool ce140f = false;    // the CE-140F
    bool hostDrive = false; // the host drive: X: alone, Y: beside the CE-140F
    std::string folder;     // the host drive's; empty: none chosen
    struct Disk {
        bool in = false;
        int side = 0;
    };
    std::array<Disk, 2> disks;   // the CE-140F's X: and Y:
};

class Inspector1403 final : public calcu::debugger::InspectorViews {
public:
    // `ramBytes`: 0x8000 (PC-1403H) or 0x2000 (PC-1403).
    Inspector1403(const Board1403& board, std::size_t ramBytes, std::function<Port11Plugs()> plugs);

    std::vector<calcu::debugger::InspectorEntry> menu() const override;
    std::optional<std::vector<std::string>> view(const std::string& name) const override;

private:
    const Board1403& board_;
    std::uint16_t base_;   // the RAM base: 8000 or E000
    std::function<Port11Plugs()> plugs_;

    std::uint8_t peek(std::uint32_t a) const { return board_.peek(static_cast<std::uint16_t>(a)); }
    std::uint16_t word(std::uint32_t a) const { return static_cast<std::uint16_t>(peek(a) | peek(a + 1) << 8); }
    // FF01, FF03 and FF07 in the order the ROM keeps them; false after a cold
    // boot before MEMORY ALL CLEAR is answered, or while the ROM moves them.
    bool pointersValid() const;

    std::vector<std::string> pointers() const;
    std::vector<std::string> inventory() const;
    std::vector<std::string> sc61860() const;
    std::vector<std::string> basicArea() const;
    std::vector<std::string> dump(const std::string& title, std::uint32_t lo, std::uint32_t hi) const;
};

} // namespace c1403
