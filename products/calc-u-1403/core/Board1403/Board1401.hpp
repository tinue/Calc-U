#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board1403/Sc61860Board.hpp"

// The PC-1401 and PC-1402 around their SC61860A08, the PC-1421 around its
// SC61860A12: no gate array, no ROM banks. Address decoding (PC-1403-Ref PC-140x/PC-1401-Memory-Map.md):
//   2000-47FF  RAM from the model's base to 47FF: 3800 (PC-1401 and
//              PC-1421, 4 KB), 2000 (PC-1402, 10 KB)
//   6000-7FFF  display RAM 6000-60BF, with images over the rest (7000:
//              Gindhart; the decoding is unverified)
//   8000-FFFF  the BASIC ROM (SC613256)
// Everything else reads as open bus (unverified), which the ROM's RAM probe
// at cold start takes for no RAM. The keyboard's phase-2 strobes are IB1-IB6;
// the POWER switch at OFF makes IB1 read high (Keyboard1403). The 11-pin
// port (PC-1403-Ref Shared/11-Pin-Port.md, after Kainka): BUSY FO b0, DOUT
// FO b1, XOUT the control port's b4-b6 = 001, ACK IB b6, DIN IB b7; it has
// no IO1 and IO2.

namespace c1403 {

class Board1401 final : public Sc61860Board {
public:
    static constexpr std::uint32_t kCyclesPerSecond = 192'000;          // 576 kHz / 3
    static constexpr std::uint32_t kPc1421CyclesPerSecond = 256'000;   // 768 kHz / 3 (unverified)
    static constexpr std::uint16_t kRamEnd = 0x4800;
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified

    // What the models of the generation differ in.
    struct Model {
        std::uint16_t ramStart;
        std::uint32_t cyclesPerSecond;
        const Keyboard1403::Matrix* keys;
        const Lcd1403::Panel* panel;
    };
    static Model pc1401();
    static Model pc1402();
    // The PC-1421: the PC-1401's RAM, its own keys and symbols.
    static Model pc1421();

    // `soundRate`: the buzzer's samples per second, 0 for none.
    explicit Board1401(const Model& model, int soundRate = 0);

    // The CPU ROM (0000-1FFF) and the BASIC ROM (8000-FFFF).
    void loadRoms(std::span<const std::uint8_t> cpuRom, std::span<const std::uint8_t> basicRom);

    std::uint16_t ramStart() const { return ramStart_; }

    void coldStart() override;
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const override;
    bool writable(std::uint16_t a) const override;

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override { return peek(a); }
    void write(std::uint16_t a, std::uint8_t v) override;
    std::uint8_t inA() override { return keyboard().senseIa(ia_, static_cast<std::uint8_t>(ib_ & 0x3F)); }
    std::uint8_t inB() override;
    void outC(std::uint8_t v) override { control(v); }
    void outF(std::uint8_t v) override {
        drive(Port11Lines{(v & 0x01) != 0, lines_.xout, static_cast<std::uint8_t>((v & 0x02) ? kDout : 0)});
    }

private:
    std::uint16_t ramStart_;
    std::vector<std::uint8_t> ram_;
    std::vector<std::uint8_t> basic_;
};

} // namespace c1403
