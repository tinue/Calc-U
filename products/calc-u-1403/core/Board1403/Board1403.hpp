#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board1403/Buzzer1403.hpp"
#include "Board1403/Keyboard1403.hpp"
#include "Board1403/Lcd1403.hpp"
#include "Board1403/Port11.hpp"
#include "CPU/Sc61860.hpp"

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
// The control port's b4-b6 also sound the buzzer (Buzzer1403.hpp).

namespace c1403 {

class Board1403 final : public Sc61860Bus {
public:
    static constexpr std::uint32_t kCyclesPerSecond = 256'000;   // 768 kHz / 3
    static constexpr std::size_t kBankSize = 0x4000;
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified

    // `ramBytes`: 0x8000 (1403H) or 0x2000 (1403); `soundRate`: the
    // buzzer's samples per second, 0 for none.
    explicit Board1403(std::size_t ramBytes, int soundRate = 0);

    // The CPU ROM and the four banks, latch 08-0B in order.
    void loadRoms(std::span<const std::uint8_t> cpuRom, const std::array<std::span<const std::uint8_t>, 4>& banks);

    Sc61860& cpu() { return cpu_; }
    const Sc61860& cpu() const { return cpu_; }
    Lcd1403& lcd() { return lcd_; }
    const Lcd1403& lcd() const { return lcd_; }
    Keyboard1403& keyboard() { return keyboard_; }
    Buzzer1403& buzzer() { return buzzer_; }
    const Buzzer1403& buzzer() const { return buzzer_; }
    std::uint8_t bankLatch() const { return bank_; }
    // The EXT and the key strobe latch as last written (whether a read
    // gives them back is unverified, so the INSPECTOR asks here).
    std::uint8_t extLatch() const { return ext_; }
    std::uint8_t keyStrobes() const { return strobes_; }

    // The board's time in CPU cycles, run or switched off, as the machine
    // tells it after each step (elapse); the display's duty runs on it.
    std::uint64_t clock() const { return clock_; }
    // XOUT goes to the devices' cassette jacks as it runs; XIN, read after
    // each step, is what the buzzer passes through for 11x.
    void elapse(int cycles) {
        clock_ += static_cast<std::uint64_t>(cycles);
        buzzer_.advanceTo(clock_);
        buzzer_.setXin(xin(0), clock_);
    }
    // The display since the last reading (Lcd1403::output).
    calcu::machine::DisplayOutput readDisplay() { return lcd_.output(clock()); }

    // Power on with the RAM as it was (a reset); coldStart() also empties
    // the RAM and the display RAM.
    void reset();
    void coldStart();

    // What a read of `a` (2000-FFFF) gives; no read on this board has an
    // effect. `bank` 0-3 reads 4000-7FFF from that ROM bank instead of the
    // latched one (the debugger's banked peek).
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const;
    // Whether a write to `a` reaches anything: RAM, the display, a latch.
    static bool writable(std::uint16_t a);

    // The devices on the 11-pin port; each outlives its plugging. They see
    // the same lines, the port's ACK and data lines are the wired-OR of theirs.
    void plugPort11(Port11Device* d);
    void unplugPort11(Port11Device* d);

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override;
    void write(std::uint16_t a, std::uint8_t v) override;
    // OUT5 is wired to IA8, as on every PC-1403 sold: the ROM drives OUT5 at
    // each start and sets FF16 b7 (Japanese printer mode) when IA8 does not
    // follow (PC-1403-Ref PC-140x-System-RAM.md, FF16).
    std::uint8_t inA() override {
        return static_cast<std::uint8_t>(keyboard_.senseIa(ia_, static_cast<std::uint8_t>(strobes_ & 0x7F)) | (strobes_ & 0x80));
    }
    std::uint8_t inB() override;
    void outA(std::uint8_t v) override { ia_ = v; }
    void outB(std::uint8_t v) override { ib_ = v; }
    void outC(std::uint8_t v) override;
    void outF(std::uint8_t v) override;
    // TEST 08 the ON key (BRK), TEST 80 XIN; TEST 40 (RESET) reads 0.
    std::uint8_t testInputs() override {
        return static_cast<std::uint8_t>((keyboard_.brk() ? 0x08 : 0x00) | (xin(0) ? 0x80 : 0x00));
    }
    // XIN (11-pin pin 6), the wired-OR of the devices': low without one;
    // `after` cycles on from the board's clock.
    bool xin(std::uint32_t after) override;
    bool keyHeld() override { return keyboard_.anyHeld(); }

private:
    Sc61860 cpu_;
    Lcd1403 lcd_;
    Keyboard1403 keyboard_;
    Buzzer1403 buzzer_;
    std::array<std::vector<std::uint8_t>, 4> banks_;
    std::vector<std::uint8_t> ram_;
    std::uint8_t bank_ = 0x08;
    std::uint8_t ext_ = 0;
    std::uint8_t strobes_ = 0;
    std::uint8_t ia_ = 0, ib_ = 0;
    std::uint64_t clock_ = 0;
    std::vector<Port11Device*> devices_;
    Port11Lines lines_;
    bool ack_ = false;           // as last seen, for peek
    std::uint8_t pins_ = 0;      // the devices' data lines, as last seen

    // The computer's lines changed or are about to be read: the devices
    // catch up to now.
    void syncPort11();
    void drive(Port11Lines l);
};

} // namespace c1403
