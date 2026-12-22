#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board/Sc61860Board.hpp"

// Board B: the PC-1403 and PC-1403H around their SC61860A31. Address
// decoding (PC-1403-Ref PC-140x/PC-1403-Memory-Map.md):
//   3000-31FF  display RAM (3000-30BF, image at 3100)
//   3A00-3BFF  EXT latch: the 11-pin data lines IO1, IO2, DOUT, DIN
//              (read-back unverified)
//   3C00-3DFF  ROM bank latch: write; read: low nibble the bank, b7 ACK
//   3E00-3FFF  key strobes KO1-KO7 (D0-D6), OUT5 (D7), which IA8 reads back
//   4000-7FFF  the selected ROM bank; only its low two bits count
//   8000-FFFF  RAM: 32 KB (1403H), or 8 KB at E000 with images (1403)
// Everything else reads as open bus. The 11-pin port (Port11.hpp): BUSY is
// FO b2, XOUT the control port's b4-b6 = 001, ACK 3C00 b7, and IB b4-b7
// read the data pins: what the EXT latch drives or a device pulls high.
// The control port's b4-b6 also sound the buzzer (Sc61860Buzzer.hpp).

namespace c1403 {

class Board1403 final : public Sc61860Board {
public:
    static constexpr std::uint32_t kCyclesPerSecond = 256'000;   // 768 kHz / 3
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified

    // `ramBytes`: 0x8000 (1403H) or 0x2000 (1403); `soundRate`: the
    // buzzer's samples per second, 0 for none.
    explicit Board1403(std::size_t ramBytes, int soundRate = 0);

    // The CPU ROM and the four banks, latch 08-0B in order.
    void loadRoms(std::span<const std::uint8_t> cpuRom, const std::array<std::span<const std::uint8_t>, 4>& banks);

    // The EXT and the key strobe latch as last written (whether a read
    // gives them back is unverified, so the INSPECTOR asks here).
    std::uint8_t extLatch() const { return ext_; }
    std::uint8_t keyStrobes() const { return strobes_; }

    void reset() override;
    void coldStart() override;
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const override;
    bool writable(std::uint16_t a) const override;
    bool ram(std::uint16_t a) const override { return a >= 0x8000; }
    int banks() const override { return static_cast<int>(banks_.size()); }
    std::uint8_t firstBankLatch() const override { return 0x08; }
    std::uint8_t bankLatch() const override { return bank_; }

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override;
    void write(std::uint16_t a, std::uint8_t v) override;
    // OUT5 is wired to IA8, as on every PC-1403 sold: the ROM drives OUT5 at
    // each start and sets FF16 b7 (Japanese printer mode) when IA8 does not
    // follow (PC-1403-Ref PC-140x-System-RAM.md, FF16).
    std::uint8_t inA() override {
        return static_cast<std::uint8_t>(keyboard().senseIa(ia_, static_cast<std::uint8_t>(strobes_ & 0x7F)) |
                                         (strobes_ & 0x80));
    }
    std::uint8_t inB() override;
    void outC(std::uint8_t v) override { control(v); }
    void outF(std::uint8_t v) override { drive(Port11Lines{(v & 0x04) != 0, lines_.xout, lines_.data}); }

private:
    std::array<std::vector<std::uint8_t>, 4> banks_;
    std::vector<std::uint8_t> ram_;
    std::uint8_t bank_ = 0x08;
    std::uint8_t ext_ = 0;
    std::uint8_t strobes_ = 0;
};

} // namespace c1403
