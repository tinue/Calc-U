#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "machine/Descriptor.hpp"
#include "machine/Display.hpp"

// The PC-1403's display: the SC43536's 192 bytes of RAM at 3000-30BF (image at
// 3100-31BF), 24 characters of 5 x 7 dots and the status symbols at
// 303C/303D/307C. Mapping: PC-1403-Ref PC-140x/PC-140x-Display.md (dot
// addressing, status symbols).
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
    static constexpr int kPositions = 24, kColumns = 5, kRows = 7;
    static constexpr std::size_t kRamSize = 0xC0;

    std::uint8_t read(std::uint8_t offset) const { return offset < kRamSize ? ram_[offset] : 0xFF; }
    // `now`: the board's clock in CPU cycles, never going back.
    void write(std::uint8_t offset, std::uint8_t v, std::uint64_t now);
    // The control port's value: b0 DIS, b3 OFF.
    void setControl(std::uint8_t port, std::uint64_t now);

    // RAM offset of position p (1-24), column c (0 = left .. 4 = right).
    static std::uint8_t columnOffset(int p, int c);

    // What is lit at `now` (the dots, a symbol's `on`), and as brightness
    // the duty of each dot and symbol since the last output(), which starts
    // the next window at `now`; with no cycle since then, what is lit now.
    // `on`: the panel is not switched off (OFF).
    calcu::machine::DisplayOutput output(std::uint64_t now);
    static calcu::machine::DisplayDescriptor descriptor();

private:
    static constexpr std::size_t kBits = kRamSize * 8;

    std::uint8_t litMask(std::size_t offset) const;
    void settle(std::size_t offset, std::uint64_t now);
    void settleAll(std::uint64_t now);

    std::array<std::uint8_t, kRamSize> ram_{};
    bool dis_ = false, off_ = false;
    // Per RAM bit the cycles lit in this window, counted up to settled_ of its byte.
    std::array<std::uint64_t, kBits> litCycles_{};
    std::array<std::uint64_t, kRamSize> settled_{};
    std::uint64_t windowStart_ = 0;
};

} // namespace c1403
