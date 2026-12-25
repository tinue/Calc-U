#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board/Sc61860Board.hpp"

// Board B: the PC-1403 and PC-1403H around their SC61860A31, the PC-1460
// around its SC61860A29. Address decoding (PC-1403-Ref
// PC-140x/PC-1403-Memory-Map.md):
//   3000-31FF  display RAM (3000-30BF, image at 3100)
//   3A00-3BFF  EXT latch: the 11-pin data lines IO1, IO2, DOUT, DIN
//              (read-back unverified)
//   3C00-3DFF  ROM bank latch: write; read: low nibble the bank, b7 ACK
//   3E00-3FFF  key strobes KO1-KO7 (D0-D6), OUT5 (D7), which IA8 reads back
//   4000-7FFF  the selected ROM bank; only its low two bits count
//   8000-FFFF  RAM: 32 KB (1403H), or 8 KB at E000 with images (1403); on
//              the PC-1460 its RAM card of 2-32 KB, at the top with images
//              below, which its ROM's probe looks for
//              [ROM:pc1460/extrom02.bin@4507]; open bus without one
// Everything else reads as open bus. The 11-pin port (Port11.hpp): BUSY is
// FO b2, XOUT the control port's b4-b6 = 001, ACK 3C00 b7, and IB b4-b7
// read the data pins: what the EXT latch drives or a device pulls high.
// The control port's b4-b6 also sound the buzzer (Sc61860Buzzer.hpp).
// The PC-1460 (PC-1403-Ref PC-14x5-1475/PC-1460-ROM.md) has its banks at the
// latch values 00-03; its 15-pin serial port has no peer, so its lines idle.

namespace c1403 {

class Board1403 final : public Sc61860Board, public RamCardSlots {
public:
    static constexpr std::uint32_t kCyclesPerSecond = 256'000;   // 768 kHz / 3
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified

    // `ramBytes`: the board's own RAM, 0x8000 (1403H) or 0x2000 (1403), or
    // 0 for a card slot (1460), empty; `soundRate`: the buzzer's samples per
    // second, 0 for none; `firstBank`: the latch value of the first ROM bank.
    explicit Board1403(std::size_t ramBytes, int soundRate = 0, std::uint8_t firstBank = 0x08,
                       const Sc61860Keyboard::Matrix& keys = Sc61860Keyboard::pc1403());

    // The CPU ROM and the four banks in the order of their latch values.
    void loadRoms(std::span<const std::uint8_t> cpuRom, const std::array<std::span<const std::uint8_t>, 4>& banks);

    // The EXT and the key strobe latch as last written (whether a read
    // gives them back is unverified, so the INSPECTOR asks here).
    std::uint8_t extLatch() const { return ext_; }
    std::uint8_t keyStrobes() const { return strobes_; }

    void reset() override;
    void coldStart() override;
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const override;
    bool writable(std::uint16_t a) const override;
    bool ram(std::uint16_t a) const override { return a >= 0x8000 && !ram_.empty(); }
    int banks() const override { return static_cast<int>(banks_.size()); }
    std::uint8_t firstBankLatch() const override { return firstBank_; }
    std::uint8_t bankLatch() const override { return bank_; }

    bool hasCardSlot() const { return cardSlot_; }
    // RamCardSlots: slot 0, on a board without RAM of its own.
    RamCardSlots* cardSlots() override { return cardSlot_ ? this : nullptr; }
    bool setCard(int slot, std::vector<std::uint8_t> bytes) override;
    std::vector<std::uint8_t> takeCard(int slot) override;
    const std::vector<std::uint8_t>& card(int slot) const override;
    std::uint64_t cardRevision(int) const override { return cardRevision_; }
    // The OFF routine's mark: FF1E := A5, then FF00-FF1F copied to the card's
    // start + 06 [ROM:pc1460/introm.bin@04CE]. Without it the power-on code
    // asks MEMORY ALL CLEAR O.K.? [ROM:pc1460/extrom02.bin@417C].
    std::vector<std::uint8_t> cardSwitchedOff(int slot) const override;
    std::uint32_t cardsStart() const override { return 0x10000u - static_cast<std::uint32_t>(ram_.size()); }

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
    std::vector<std::uint8_t> ram_;   // the board's own, or the card in the slot
    bool cardSlot_;                   // it is the card's: a cold start leaves it
    std::uint64_t cardRevision_ = 0;
    std::uint8_t firstBank_;
    std::uint8_t bank_ = firstBank_;
    std::uint8_t ext_ = 0;
    std::uint8_t strobes_ = 0;
};

} // namespace c1403
