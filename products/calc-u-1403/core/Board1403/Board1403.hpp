#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "Board1403/Keyboard1403.hpp"
#include "Board1403/Lcd1403.hpp"
#include "CPU/Sc61860.hpp"

// Board B: the PC-1403 and PC-1403H around their SC61860A31. Address
// decoding (PC-1403-Ref PC-140x/PC-1403-Memory-Map.md):
//   3000-31FF  display RAM (3000-30BF, image at 3100)
//   3A00-3BFF  EXT latch (11-pin EXT1-EXT4; read-back unverified)
//   3C00-3DFF  ROM bank latch: write; read: low nibble the bank, b7 ACK
//   3E00-3FFF  key strobes KO1-KO7 (D0-D6), OUT5 (D7)
//   4000-7FFF  the selected ROM bank; only its low two bits count
//   8000-FFFF  RAM: 32 KB (1403H), or 8 KB at E000 with images (1403)
// Everything else reads as open bus. The 11-pin port is not yet wired:
// its inputs read idle.

namespace c1403 {

class Board1403 final : public Sc61860Bus {
public:
    static constexpr std::uint32_t kCyclesPerSecond = 256'000;   // 768 kHz / 3
    static constexpr std::size_t kBankSize = 0x4000;
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified

    // `ramBytes`: 0x8000 (1403H) or 0x2000 (1403).
    explicit Board1403(std::size_t ramBytes);

    // The CPU ROM and the four banks, latch 08-0B in order.
    void loadRoms(std::span<const std::uint8_t> cpuRom, const std::array<std::span<const std::uint8_t>, 4>& banks);

    Sc61860& cpu() { return cpu_; }
    const Sc61860& cpu() const { return cpu_; }
    Lcd1403& lcd() { return lcd_; }
    const Lcd1403& lcd() const { return lcd_; }
    Keyboard1403& keyboard() { return keyboard_; }
    std::uint8_t bankLatch() const { return bank_; }

    // Power on with the RAM as it was (a reset); coldStart() also empties
    // the RAM and the display RAM.
    void reset();
    void coldStart();

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override;
    void write(std::uint16_t a, std::uint8_t v) override;
    std::uint8_t inA() override { return keyboard_.senseIa(ia_, static_cast<std::uint8_t>(strobes_ & 0x7F)); }
    std::uint8_t inB() override { return ib_; }
    void outA(std::uint8_t v) override { ia_ = v; }
    void outB(std::uint8_t v) override { ib_ = v; }
    void outC(std::uint8_t v) override { lcd_.setOn((v & 0x01) != 0); }
    std::uint8_t testInputs() override { return keyboard_.brk() ? 0x08 : 0x00; }   // TEST 40 (RESET) reads 0
    bool keyHeld() override { return keyboard_.anyHeld(); }

private:
    Sc61860 cpu_;
    Lcd1403 lcd_;
    Keyboard1403 keyboard_;
    std::array<std::vector<std::uint8_t>, 4> banks_;
    std::vector<std::uint8_t> ram_;
    std::uint8_t bank_ = 0x08;
    std::uint8_t ext_ = 0;
    std::uint8_t strobes_ = 0;
    std::uint8_t ia_ = 0, ib_ = 0;
};

} // namespace c1403
