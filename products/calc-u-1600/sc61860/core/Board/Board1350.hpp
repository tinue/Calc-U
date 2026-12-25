#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board/Sc61860Board.hpp"

// The PC-1350 around its SC61860A13: a gate array that decodes A9-A15, no
// ROM banks. Address decoding (PC-1403-Ref PC-1350-1360/PC-1350-Memory-Map.md):
//   2000-5FFF  the RAM card: 16 KB (CE-202M) from 2000; 8 KB (CE-201M) at
//              4000-5FFF with its image at 2000-3FFF
//   6000-6FFF  the machine's own RAM, 4 KB, with the ROM's system cells
//   7000-79FF  the five LCD drivers, 192 bytes each at the start of their
//              512-byte block, again 256 bytes higher
//   7E00-7FFF  the key strobe, a bit per line: b0-b6 KO1-KO7 (write only)
//   8000-FFFF  the BASIC ROM
// Everything else reads as open bus (unverified).
// Not here: the program module and the extension ROM that FO b0 and 77FF b7
// put at 8000. The ROM looks for the module at each start
// [ROM:pc1350/bas-1350.rom@8816] and finds the BASIC ROM, which takes no
// write.
// KO7 reads the link of the export model (Sc61860Keyboard).
// The 11-pin port as the ROM drives it: BUSY FO b2, DOUT FO b1, ACK IB b6,
// DIN IB b7, XOUT the control port's b4-b6 = 001
// [ROM:pc1350/bas-1350.rom@A3E8]; no IO1 and IO2. The 15-pin serial port
// (IB b0-b5, FO b3) has no peer: its lines read as latched.

namespace c1403 {

class Board1350 final : public Sc61860Board, public RamCardSlots {
public:
    static constexpr std::uint32_t kCyclesPerSecond = 256'000;   // 768 kHz / 3
    static constexpr std::uint16_t kCardStart = 0x2000, kRamStart = 0x6000, kRamEnd = 0x7000;
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified

    // The slot empty. `soundRate`: the buzzer's samples per second, 0 for none.
    explicit Board1350(int soundRate = 0);

    // The CPU ROM (0000-1FFF) and the BASIC ROM (8000-FFFF).
    void loadRoms(std::span<const std::uint8_t> cpuRom, std::span<const std::uint8_t> basicRom);

    // RamCardSlots: one slot, for 8 or 16 KB. The RAM starts at the card, or
    // at 6000 without one.
    RamCardSlots* cardSlots() override { return this; }
    bool setCard(int slot, std::vector<std::uint8_t> bytes) override;
    std::vector<std::uint8_t> takeCard(int slot) override;
    const std::vector<std::uint8_t>& card(int slot) const override;
    std::uint64_t cardRevision(int slot) const override { return slot == 0 ? cardRevision_ : 0; }
    // The OFF routine copies the system cells 6F00-6F29 to the start + 06 of
    // the RAM that 6F00 names [ROM:pc1350/cpu-1350.rom@14EE]; the start takes
    // them back from there [ROM:pc1350/bas-1350.rom@86CA].
    std::vector<std::uint8_t> cardSwitchedOff(int slot) const override;
    std::uint32_t cardsStart() const override;

    void reset() override;
    void coldStart() override;
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const override;
    bool writable(std::uint16_t a) const override;
    bool ram(std::uint16_t a) const override { return (a >= kRamStart && a < kRamEnd) || onCard(a); }

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override { return peek(a); }
    void write(std::uint16_t a, std::uint8_t v) override;
    std::uint8_t inA() override { return keyboard().senseIa(ia_, strobes_); }
    std::uint8_t inB() override { return portIb(); }
    void outC(std::uint8_t v) override { control(v); }
    void outF(std::uint8_t v) override;

private:
    bool onCard(std::uint16_t a) const { return a >= kCardStart && a < kRamStart && !card_.empty(); }
    std::size_t cardOffset(std::uint16_t a) const { return static_cast<std::size_t>(a - kCardStart) & (card_.size() - 1); }
    // The LCD RAM offset of `a` (7000-79FF), or none past a driver's 192 bytes.
    static std::optional<std::uint16_t> lcdOffset(std::uint16_t a) { return Sc61860Lcd::fiveDriverOffset(a, 0x7000); }

    std::vector<std::uint8_t> ram_;
    std::vector<std::uint8_t> basic_;
    std::vector<std::uint8_t> card_;
    std::uint64_t cardRevision_ = 0;
    std::uint8_t strobes_ = 0;
};

} // namespace c1403
