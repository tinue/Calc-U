#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "machine/Descriptor.hpp"
#include "machine/Display.hpp"

// The display of an SC61860 board: the RAM of its LCD drivers, 192 bytes
// each, and the status symbols in it. The panel is the model's (Panel): a
// PC-140x has one SC43536 (PC-1403 3000-30BF, PC-1401 6000-60BF) and
// characters of 5 x 7 dots, PC-1403/1403H 24 of them, PC-1401/1402 16, with
// the symbols at the offsets 3C/3D/7C (PC-1403-Ref PC-140x/PC-140x-Display.md,
// dot addressing, status symbols). The PC-1360 and the PC-1350 have five
// SC43537 and a glass of 150 x 32 dots without character cells (PC-1403-Ref
// PC-1350-1360/PC-1360-Memory-Map.md, Display RAM); the board numbers the
// RAM of driver d from d x C0. The PC-1261 has two SC43536 and two lines of
// 24 characters (PC-1403-Ref PC-125x-126x/PC-1260-Memory-Map.md, Display RAM).
//
// What lights (PC-140x-Display.md, Turning the display on and off): a dot or
// a symbol while control-port bit b0 (DIS) is high and its RAM bit is set;
// a PC-140x's BUSY also while DIS is low, whatever its bit; nothing while b3 (OFF) is
// set. A running program keeps DIS low but for short moments, so output()
// reports per dot and symbol, besides whether it is lit at the reading, the
// share of the time it was lit since the last output() (the duty): the light
// is counted at each RAM write, each change of the control port and each
// reading, not per instruction. The glass of descriptor() (sessions/Glass)
// turns the duty of each reading into how dark a dot looks.

namespace c1403 {

class Sc61860Lcd {
public:
    static constexpr int kColumns = 5, kRows = 7;
    static constexpr std::size_t kRamSize = 0xC0;   // one driver's

    // A status symbol: byte offset, bit, name (the name of the faceplate's
    // segment box, app/Faceplate1403Layout). A segment pair lit by one bit
    // is two symbols.
    struct Symbol {
        std::uint16_t offset;
        std::uint8_t bit;
        const char* name;
    };
    // Where a dot is in the RAM.
    struct Dot {
        std::uint16_t offset;
        std::uint8_t bit;
    };
    // A model's glass: its characters, where their dots are in the RAM, its
    // symbols; or, with no characters, its dots.
    struct Panel {
        int positions;   // a line's; 0: a glass of dots (width, height, dotAt)
        // RAM offset of position p (1-positions), column c (0 = left .. 4 = right).
        std::uint8_t (*columnOffset)(int p, int c);
        std::span<const Symbol> symbols;
        int width = 0, height = 0;
        Dot (*dotAt)(int x, int y) = nullptr;
        std::size_t drivers = 1;
        bool busyWhileDark = true;   // BUSY (3D b0) lights while DIS is low
        int lines = 1;               // of characters; more than one: dotAt

        int frameWidth() const { return positions ? positions * kColumns : width; }
        int frameHeight() const { return positions ? lines * kRows : height; }
        std::size_t ramSize() const { return drivers * kRamSize; }
        Dot dot(int x, int y) const {
            if (dotAt) return dotAt(x, y);
            return Dot{columnOffset(x / kColumns + 1, x % kColumns), static_cast<std::uint8_t>(y)};
        }
    };
    static const Panel& pc1403();   // PC-1403 and PC-1403H
    static const Panel& pc1401();   // PC-1401 and PC-1402
    static const Panel& pc1421();   // the PC-1401's dots, its own symbols
    static const Panel& pc1350();   // the PC-1360's dots, its own symbols
    static const Panel& pc1360();
    static const Panel& pc1261();
    // The text on a glass of dots: 24 characters of 6 x 8 dots a row from
    // column 6, the columns before it left blank [ROM:pc1360/B1-1360.rom@52DF].
    static constexpr int kDotGlassTextLeft = 6;

    // The RAM offset of the address `a` on a board with five drivers from
    // `first` up, 0200 apart, each one's image 256 bytes higher; none past a
    // driver's bytes.
    static std::optional<std::uint16_t> fiveDriverOffset(std::uint16_t a, std::uint16_t first) {
        if (a < first || a >= first + 5 * 0x200) return std::nullopt;
        const unsigned offset = (a - first) & 0xFF;
        if (offset >= kRamSize) return std::nullopt;
        return static_cast<std::uint16_t>(((a - first) >> 9) * kRamSize + offset);
    }

    explicit Sc61860Lcd(const Panel& panel);
    const Panel& panel() const { return *panel_; }

    std::uint8_t read(std::uint16_t offset) const { return offset < ram_.size() ? ram_[offset] : 0xFF; }
    // Whether the ROM has the symbol `name` set, lit or the display off.
    bool symbolSet(std::string_view name) const;
    // `now`: the board's clock in CPU cycles, never going back.
    void write(std::uint16_t offset, std::uint8_t v, std::uint64_t now);
    // The control port's value: b0 DIS, b3 OFF.
    void setControl(std::uint8_t port, std::uint64_t now);

    // What is lit at `now` (the dots, a symbol's `on`), and as brightness
    // the duty of each dot and symbol since the last output(), which starts
    // the next window at `now`; with no cycle since then, what is lit now.
    // `on`: the panel is not switched off (OFF).
    calcu::machine::DisplayOutput output(std::uint64_t now);
    static calcu::machine::DisplayDescriptor descriptor(const Panel& panel);

private:
    std::uint8_t litMask(std::size_t offset) const;
    void settle(std::size_t offset, std::uint64_t now);
    void settleAll(std::uint64_t now);

    const Panel* panel_;
    std::vector<std::uint8_t> ram_;
    bool dis_ = false, off_ = false;
    // Per RAM bit the cycles lit in this window, counted up to settled_ of its byte.
    std::vector<std::uint64_t> litCycles_;
    std::vector<std::uint64_t> settled_;
    std::uint64_t windowStart_ = 0;
};

} // namespace c1403
