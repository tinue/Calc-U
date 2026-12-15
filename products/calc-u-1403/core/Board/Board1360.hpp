#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board/Sc61860Board.hpp"

// The PC-1360 around its SC61860A23 and the gate array LZ92K34. Address
// decoding (PC-1403-Ref PC-1350-1360/PC-1360-Memory-Map.md; the gate array
// decodes A9-A15, so each register fills a 512-byte block):
//   2800-31FF  the five LCD drivers, 192 bytes each at the start of their
//              block, again 256 bytes higher: display and system RAM
//   3400-35FF  BANK R: the system-ROM bank, b0-b2
//   3600-37FF  BANK D: the PC-1360K's kanji-ROM page; nothing here
//   3800-39FF  PORT U: PO5 the 11-pin BUSY (b0), PO6-PO8 the serial ER, RR, RS
//   3A00-3BFF  PORT L: PO1-PO4 the 11-pin IO1, IO2, DOUT, DIN
//   3C00-3DFF  SLOT: how the two RAM cards share 8000-FFFF (below)
//   3E00-3FFF  KEY: the key strobe, binary: 1-8 drives KS1-KS8, 0F all
//   4000-7FFF  the selected bank of the 128 KB system ROM
//   8000-FFFF  the RAM cards
// The registers are write-only, four bits wide (data inputs D0-D3); a read
// of one, like everything not listed, gives the open bus.
//
// The cards: slot 1 is RAM bank C0, slot 2 C1, port F b2 selects. With 04
// in SLOT (the ROM's setting to probe a card, and for two cards above 32 KB)
// the selected card fills 8000-FFFF, repeating in it. With 08-0B (two cards
// of 32 KB or less together) slot 2's card of 2, 4, 8 or 16 KB sits at the
// top and slot 1's card just below it; 00-03 (only the ROM's self-test) put
// slot 1 at the top with that size. How the gate array decodes SLOT is read
// off the ROM's uses (unverified); below the cards it reads the open bus.
//
// The 11-pin port (Port11.hpp's lines; 11-Pin-Port.md, PC-1360 column):
// BUSY PORT U b0, the data lines PORT L b0-b3, read back with the devices'
// on IB b0-b3, ACK IB b4; XOUT the control port's b4-b6 = 001 and XIN TEST
// 80, as on every board. KS8 reads the model jumper (Sc61860Keyboard): this
// is the export PC-1360.

namespace c1403 {

class Board1360 final : public Sc61860Board {
public:
    static constexpr std::uint32_t kCyclesPerSecond = 256'000;   // 768 kHz / 3
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified
    static constexpr std::size_t kBanks = 8;
    static constexpr std::uint8_t kSlotBanked = 0x04;   // SLOT: one card at a time

    // The cards in slot 1 and slot 2: 0 (none) or 2, 4, 8, 16 or 32 KB.
    // `soundRate`: the buzzer's samples per second, 0 for none.
    Board1360(std::size_t slot1Bytes, std::size_t slot2Bytes, int soundRate = 0);

    // The CPU ROM and the eight banks of the system ROM, 0-7.
    void loadRoms(std::span<const std::uint8_t> cpuRom, const std::array<std::span<const std::uint8_t>, kBanks>& banks);

    // The write-only registers as last written.
    std::uint8_t portU() const { return portU_; }
    std::uint8_t portL() const { return portL_; }
    std::uint8_t slotRegister() const { return slot_; }
    std::uint8_t keyStrobe() const { return strobe_; }
    bool cardBankC1() const { return c1_; }

    void reset() override;
    void coldStart() override;
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const override;
    bool writable(std::uint16_t a) const override;
    bool ram(std::uint16_t a) const override { return a >= 0x8000 && cell(a) != nullptr; }
    int banks() const override { return static_cast<int>(kBanks); }
    std::uint8_t bankLatch() const override { return bank_; }

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override { return peek(a); }
    void write(std::uint16_t a, std::uint8_t v) override;
    std::uint8_t inA() override { return keyboard().senseIa(ia_, strobeLines()); }
    std::uint8_t inB() override;
    void outC(std::uint8_t v) override { control(v); }
    void outF(std::uint8_t v) override { c1_ = (v & 0x04) != 0; }

private:
    // The card byte the CPU reaches at `a` (8000-FFFF), nullptr where no card is.
    const std::uint8_t* cell(std::uint16_t a) const;
    std::uint8_t* cell(std::uint16_t a) {
        return const_cast<std::uint8_t*>(static_cast<const Board1360&>(*this).cell(a));
    }
    // The LCD RAM offset of `a` (2800-31FF), or none past a driver's 192 bytes.
    static std::optional<std::uint16_t> lcdOffset(std::uint16_t a);
    // The KS lines KEY drives (bit n: KS n + 1); 09-0E drive none (unverified).
    std::uint8_t strobeLines() const;

    std::array<std::vector<std::uint8_t>, kBanks> banks_;
    std::array<std::vector<std::uint8_t>, 2> cards_;
    std::uint8_t bank_ = 0;
    std::uint8_t portU_ = 0, portL_ = 0;
    std::uint8_t slot_ = kSlotBanked;
    std::uint8_t strobe_ = 0;
    bool c1_ = false;
};

} // namespace c1403
