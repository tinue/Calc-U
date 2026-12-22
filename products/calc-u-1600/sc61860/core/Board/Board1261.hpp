#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board/Sc61860Board.hpp"

// The PC-1261 around its SC61860A11: no gate array, no ROM banks. Address
// decoding, the CPU's own (PC-1403-Ref PC-125x-126x/PC-1260-Memory-Map.md):
//   2000-27FF  display RAM 1, 2000-20BF, with images at each 256 bytes (the
//              decoding within the block is unverified)
//   2800-2FFF  display RAM 2, 2800-28BF, the same
//   3000-3FFF  images of both (A12 is not decoded)
//   4000-67FF  RAM, 10 KB
//   8000-FFFF  the BASIC ROM
// Everything else reads as open bus (unverified). The ROM keeps its stacks
// and system cells in the display RAM's bytes that show no dots.
// The keyboard's phase-2 strobes are IB1-IB3; IB4 and the slide switch:
// Sc61860Keyboard. The 11-pin port (PC-1403-Ref Shared/11-Pin-Port.md): BUSY
// FO b0, DOUT FO b1, SEL1 IB b4 (IO1 of the later computers), SEL2 IB b5
// (IO2), ACK IB b6, DIN IB b7, XOUT the control port's b4-b6 = 001; ACK and
// DIN as its ROM reads them [ROM:pc1261/bas-1261.rom@A282]. It selects with
// SEL1 and SEL2 (Port11/SelWire), not with a code on XOUT.

namespace c1403 {

class Board1261 final : public Sc61860Board {
public:
    static constexpr std::uint32_t kCyclesPerSecond = 256'000;   // 768 kHz / 3
    static constexpr std::uint16_t kRamStart = 0x4000, kRamEnd = 0x6800;
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified

    // `soundRate`: the buzzer's samples per second, 0 for none.
    explicit Board1261(int soundRate = 0);

    // The CPU ROM (0000-1FFF) and the BASIC ROM (8000-FFFF).
    void loadRoms(std::span<const std::uint8_t> cpuRom, std::span<const std::uint8_t> basicRom);

    void reset() override;
    void coldStart() override;
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const override;
    bool writable(std::uint16_t a) const override { return ram(a) || lcdOffset(a); }
    bool ram(std::uint16_t a) const override { return a >= kRamStart && a < kRamEnd; }

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override { return peek(a); }
    void write(std::uint16_t a, std::uint8_t v) override;
    std::uint8_t inA() override { return keyboard().senseIa(ia_, static_cast<std::uint8_t>(ib_ & 0x0F)); }
    std::uint8_t inB() override;
    void outB(std::uint8_t v) override;
    void outC(std::uint8_t v) override { control(v); }
    void outF(std::uint8_t v) override;

private:
    // The display RAM offset of `a` (2000-3FFF), or none past a driver's 192 bytes.
    static std::optional<std::uint16_t> lcdOffset(std::uint16_t a);

    std::vector<std::uint8_t> ram_;
    std::vector<std::uint8_t> basic_;
};

} // namespace c1403
