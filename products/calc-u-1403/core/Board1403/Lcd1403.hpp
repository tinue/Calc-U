#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "machine/Descriptor.hpp"
#include "machine/Display.hpp"

// The display of a PC-140x: the SC43536's 192 bytes of RAM (PC-1403 3000-30BF,
// PC-1401 6000-60BF), characters of 5 x 7 dots and the status symbols at the
// offsets 3C/3D/7C. The panel is the model's (Panel): PC-1403/1403H 24
// characters, PC-1401/1402 16, each with its own symbols. Mapping:
// PC-1403-Ref PC-140x/PC-140x-Display.md (dot addressing, status symbols).
//
// What lights (PC-140x-Display.md, Turning the display on and off): a dot or
// a symbol while control-port bit b0 (DIS) is high and its RAM bit is set;
// BUSY also while DIS is low, whatever its bit; nothing while b3 (OFF) is
// set. A running program keeps DIS low but for short moments, so output()
// reports per dot and symbol, besides whether it is lit at the reading, the
// share of the time it was lit since the last output() (the duty): the light
// is counted at each RAM write, each change of the control port and each
// reading, not per instruction. The glass of descriptor() (sessions/Glass)
// turns the duty of each reading into how dark a dot looks.

namespace c1403 {

class Lcd1403 {
public:
    static constexpr int kColumns = 5, kRows = 7;
    static constexpr std::size_t kRamSize = 0xC0;

    // A status symbol: byte offset, bit, name (the name of the faceplate's
    // segment box, app/Faceplate1403Layout). A segment pair lit by one bit
    // is two symbols.
    struct Symbol {
        std::uint8_t offset, bit;
        const char* name;
    };
    // A model's glass: its characters, where their dots are in the RAM, its
    // symbols.
    struct Panel {
        int positions;
        // RAM offset of position p (1-positions), column c (0 = left .. 4 = right).
        std::uint8_t (*columnOffset)(int p, int c);
        std::span<const Symbol> symbols;
    };
    static const Panel& pc1403();   // PC-1403 and PC-1403H
    static const Panel& pc1401();   // PC-1401 and PC-1402
    static const Panel& pc1421();   // the PC-1401's dots, its own symbols

    explicit Lcd1403(const Panel& panel = pc1403()) : panel_(&panel) {}
    const Panel& panel() const { return *panel_; }

    std::uint8_t read(std::uint8_t offset) const { return offset < kRamSize ? ram_[offset] : 0xFF; }
    // `now`: the board's clock in CPU cycles, never going back.
    void write(std::uint8_t offset, std::uint8_t v, std::uint64_t now);
    // The control port's value: b0 DIS, b3 OFF.
    void setControl(std::uint8_t port, std::uint64_t now);

    // What is lit at `now` (the dots, a symbol's `on`), and as brightness
    // the duty of each dot and symbol since the last output(), which starts
    // the next window at `now`; with no cycle since then, what is lit now.
    // `on`: the panel is not switched off (OFF).
    calcu::machine::DisplayOutput output(std::uint64_t now);
    static calcu::machine::DisplayDescriptor descriptor(const Panel& panel);

private:
    static constexpr std::size_t kBits = kRamSize * 8;

    std::uint8_t litMask(std::size_t offset) const;
    void settle(std::size_t offset, std::uint64_t now);
    void settleAll(std::uint64_t now);

    const Panel* panel_;
    std::array<std::uint8_t, kRamSize> ram_{};
    bool dis_ = false, off_ = false;
    // Per RAM bit the cycles lit in this window, counted up to settled_ of its byte.
    std::array<std::uint64_t, kBits> litCycles_{};
    std::array<std::uint64_t, kRamSize> settled_{};
    std::uint64_t windowStart_ = 0;
};

} // namespace c1403
