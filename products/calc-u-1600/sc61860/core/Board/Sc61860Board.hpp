#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board/RamCardSlots.hpp"
#include "Board/Sc61860Buzzer.hpp"
#include "Board/Sc61860Keyboard.hpp"
#include "Board/Sc61860Lcd.hpp"
#include "Port11/Port11.hpp"
#include "CPU/Sc61860.hpp"

// What every board has around its SC61860: the display, the key matrix, the
// buzzer, the board's clock and the devices on the 11-pin port. The address
// decoding and the port lines are the board's own: Board1403
// (PC-1403/1403H/1460), Board1401 (PC-1401/1402/1421), Board1360 (PC-1360),
// Board1350 (PC-1350), Board1261 (PC-1261).

namespace c1403 {

class Sc61860Board : public Sc61860Bus {
public:
    std::uint32_t cyclesPerSecond() const { return cyclesPerSecond_; }
    Sc61860& cpu() { return cpu_; }
    const Sc61860& cpu() const { return cpu_; }
    Sc61860Lcd& lcd() { return lcd_; }
    const Sc61860Lcd& lcd() const { return lcd_; }
    Sc61860Keyboard& keyboard() { return keyboard_; }
    Sc61860Buzzer& buzzer() { return buzzer_; }
    const Sc61860Buzzer& buzzer() const { return buzzer_; }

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
    // The display since the last reading (Sc61860Lcd::output).
    calcu::machine::DisplayOutput readDisplay() { return lcd_.output(clock()); }

    // Power on with the RAM as it was (a reset); coldStart() also empties
    // the RAM and the display RAM.
    virtual void reset();
    virtual void coldStart();

    // What a read of `a` (2000-FFFF) gives; no read on these boards has an
    // effect. `bank` reads 4000-7FFF from that ROM bank (0-based) instead of
    // the latched one, on a board with banks (the debugger's banked peek).
    virtual std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const = 0;
    // Whether a write to `a` reaches anything: RAM, the display, a latch.
    virtual bool writable(std::uint16_t a) const = 0;
    // Whether `a` is RAM: a write stores and does nothing else (a writable
    // address that is not RAM is a device's: the display, a latch).
    virtual bool ram(std::uint16_t a) const = 0;
    // The ROM banks at 4000-7FFF, kBankSize each, numbered by their latch
    // value from firstBankLatch() (PC-1403 08-0B, PC-1460 00-03, PC-1360 00-07), and the
    // latch as written; 0 banks: none.
    static constexpr std::size_t kBankSize = 0x4000;
    virtual int banks() const { return 0; }
    virtual std::uint8_t firstBankLatch() const { return 0; }
    virtual std::uint8_t bankLatch() const { return 0; }
    // The RAM card slots; nullptr: it has none.
    virtual RamCardSlots* cardSlots() { return nullptr; }

    // The devices on the 11-pin port; each outlives its plugging. They see
    // the same lines, the port's ACK and data lines are the wired-OR of theirs.
    void plugPort11(Port11Device* d);
    void unplugPort11(Port11Device* d);

    // Sc61860Bus.
    void outA(std::uint8_t v) override { ia_ = v; }
    void outB(std::uint8_t v) override { ib_ = v; }
    // TEST 08 the ON key (BRK), TEST 80 XIN; TEST 40 (RESET) reads 0.
    std::uint8_t testInputs() override {
        return static_cast<std::uint8_t>((keyboard_.brk() ? 0x08 : 0x00) | (xin(0) ? 0x80 : 0x00));
    }
    // XIN (11-pin pin 6), the wired-OR of the devices': low without one;
    // `after` cycles on from the board's clock.
    bool xin(std::uint32_t after) override;
    bool keyHeld() override { return keyboard_.anyHeld(); }

protected:
    Sc61860Board(std::uint32_t cyclesPerSecond, const Sc61860Keyboard::Matrix& keys, const Sc61860Lcd::Panel& panel,
                 int soundRate);

    // The control port: the display (b0 DIS, b3 OFF), the buzzer and XOUT (b4-b6).
    void control(std::uint8_t v);
    // The computer's lines changed or are about to be read: the devices
    // catch up to now.
    void syncPort11();
    void drive(Port11Lines l);
    // What every IB read has: IB1-IB6 as latched, ACK as IB7, DIN as IB8, now.
    std::uint8_t portIb();
    // A ROM of `size` bytes with `image` from its start, FF behind it.
    static std::vector<std::uint8_t> romImage(std::span<const std::uint8_t> image, std::size_t size);

    std::uint8_t ia_ = 0, ib_ = 0;   // the IA and IB latches as last put out
    Port11Lines lines_;
    bool ack_ = false;               // as last seen
    std::uint8_t pins_ = 0;          // the devices' data lines, as last seen

private:
    std::uint32_t cyclesPerSecond_;
    Sc61860 cpu_;
    Sc61860Lcd lcd_;
    Sc61860Keyboard keyboard_;
    Sc61860Buzzer buzzer_;
    std::uint64_t clock_ = 0;
    std::vector<Port11Device*> devices_;
};

} // namespace c1403
