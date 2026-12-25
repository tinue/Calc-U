#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board/RamCards.hpp"
#include "Board/Sc61860Buzzer.hpp"
#include "Board/Sc61860Keyboard.hpp"
#include "Board/Sc61860Lcd.hpp"
#include "CPU/Sc61860.hpp"
#include "Port11/Port11.hpp"

// The board of a model: around its SC61860 the display, the key matrix, the
// buzzer, the board's clock and the devices on the 11-pin port (BoardDevices.cpp),
// and the address decoding and the ports (Board.cpp), built from a description
// of its wiring: which address reaches what, how the keyboard is strobed, where
// the 11-pin port's lines are (BoardSpec). The boards' descriptions, with their
// sources, are in BoardSpecs.
//
// The address space is a table of 256 pages. A page of plain ROM or RAM has a
// pointer and costs a lookup; a page with a side effect (the display, the
// registers, writes to a card) has none and takes the slow path. remap() is the
// only place that sets the pointers: after everything that moves memory, a ROM
// bank, SLOT, the card page, port F's card bank, a card, the ROMs.

namespace c1403 {

struct BoardSpec {
    // What a register of the gate array holds.
    enum class Register : std::uint8_t {
        DataLines,   // b0-b3 the 11-pin data lines IO1, IO2, DOUT, DIN
        Busy,        // b0 the 11-pin BUSY
        Bank,        // the ROM bank
        Slot,        // how two RAM cards share their region (RamCards)
        CardPage,    // b0, b1 the cards' address lines A15 and A16 (RamCards)
        Strobe,      // the key strobes
        Unused,
    };
    static constexpr std::size_t kRegisters = 7;

    // A part of the address space, from and to multiples of 0100. What no
    // region has, or a region has nothing for, reads as open bus.
    struct Region {
        enum class Kind : std::uint8_t { Ram, Rom, Bank, Cards, Lcd, Register };
        std::uint32_t from, to;
        Kind kind;
        // Ram: a RAM smaller than the region repeats through it; else the
        // region is open below the RAM.
        bool images = false;
        // Lcd: the size of a driver's block (0: one driver); a driver's 192
        // bytes repeat every 256.
        std::uint16_t driverBlock = 0;
        std::size_t drivers = 1;
        // Lcd: the 64 addresses after a driver's bytes count as writable.
        bool tailWritable = false;
        // Register: which, the bits it keeps, and whether a read gives them back.
        Register reg = Register::Unused;
        std::uint8_t bits = 0xFF;
        bool readable = false;
    };
    // The key strobes: port IB, the register with a bit per line, or the
    // register with the line's number (1-8, 0F all; 09-0E drive none, unverified).
    struct Strobe {
        enum class Kind : std::uint8_t { PortIb, Lines, Number };
        Kind kind;
        std::uint8_t mask = 0xFF;   // the bits that are strobes
        std::uint8_t echo = 0;      // register bits that IA reads back
    };
    // What a read of port IB gives: the latch's bits `latched`, ACK at
    // `ack` (0: not here), the data pins `pins` (the data lines and the
    // devices' share each pin) shifted left by `shift`.
    struct PortIb {
        std::uint8_t latched, ack, pins, shift;
        // More lines that read high, or null.
        std::uint8_t (*more)(std::uint8_t ib, const Sc61860Keyboard&) = nullptr;
        bool selects = false;   // b4 and b5 drive the data lines IO1 and IO2
    };
    // The bits of port F: 0, not here.
    struct PortF {
        std::uint8_t busy, dout, cardBank;
    };

    std::span<const Region> regions;
    Strobe strobe;
    PortIb portIb;
    PortF portF;
    int banks = 0;                 // ROM banks of 16 KB, a power of two
    std::uint8_t firstBank = 0;    // the latch value of the first
    RamCards::Layout cards = RamCards::Layout::None;
    // A display RAM cell a cold start sets, by its address; 0: none.
    std::uint16_t coldCell = 0;
    std::uint8_t coldValue = 0;
};

class Board final : public Sc61860Bus {
public:
    static constexpr std::uint8_t kOpenBus = 0xFF;   // unverified

    // What the models of one board differ in (Machine/Models1403). `ramStart`,
    // `ramBytes`: the board's own RAM.
    struct Parts {
        std::uint32_t cyclesPerSecond;
        const Sc61860Keyboard::Matrix& keys;
        const Sc61860Lcd::Panel& panel;
        std::uint32_t ramStart;
        std::size_t ramBytes;
    };
    // The card slots empty. `soundRate`: the buzzer's samples per second, 0
    // for none.
    Board(const BoardSpec& spec, const Parts& parts, int soundRate = 0);
    // The pages point into the board itself.
    Board(const Board&) = delete;
    Board& operator=(const Board&) = delete;

    // The CPU ROM (0000-1FFF), then the BASIC ROM or the banks in the order of
    // their latch values.
    void loadRoms(std::span<const std::span<const std::uint8_t>> roms);

    // A register as last written (whether a read gives it back or not).
    std::uint8_t reg(BoardSpec::Register r) const { return registers_[static_cast<std::size_t>(r)]; }
    const RamCards& cards() const { return cards_; }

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
    void reset();
    void coldStart();

    // What a read of `a` (2000-FFFF) gives; no read on these boards has an
    // effect. `bank` reads 4000-7FFF from that ROM bank (0-based) instead of
    // the latched one, on a board with banks (the debugger's banked peek).
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const;
    // Whether a write to `a` reaches anything: RAM, the display, a latch.
    bool writable(std::uint16_t a) const;
    // Whether `a` is RAM: a write stores and does nothing else (a writable
    // address that is not RAM is a device's: the display, a latch).
    bool ram(std::uint16_t a) const;
    // The ROM banks at 4000-7FFF, kBankSize each, numbered by their latch
    // value from firstBankLatch() (PC-1403 08-0B, PC-1460 00-03, PC-1360 00-07), and the
    // latch as written; 0 banks: none.
    static constexpr std::size_t kBankSize = 0x4000;
    int banks() const { return spec_.banks; }
    std::uint8_t firstBankLatch() const { return spec_.firstBank; }
    std::uint8_t bankLatch() const { return reg(BoardSpec::Register::Bank); }
    // The RAM card slots; nullptr: it has none.
    RamCards* cardSlots() { return cards_.slotCount() ? &cards_ : nullptr; }

    // The devices on the 11-pin port; each outlives its plugging. They see
    // the same lines, the port's ACK and data lines are the wired-OR of theirs.
    void plugPort11(Port11Device* d);
    void unplugPort11(Port11Device* d);

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override {
        const std::uint8_t* page = readable_[a >> 8];
        return page ? page[a & 0xFF] : readSlow(a);
    }
    void write(std::uint16_t a, std::uint8_t v) override {
        if (std::uint8_t* page = writable_[a >> 8]) page[a & 0xFF] = v;
        else writeSlow(a, v);
    }
    void outA(std::uint8_t v) override { ia_ = v; }
    std::uint8_t inA() override;
    std::uint8_t inB() override;
    void outB(std::uint8_t v) override;
    void outC(std::uint8_t v) override { control(v); }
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
    friend class RamCards;   // remap(), when a card comes or goes
    using Region = BoardSpec::Region;

    void remap();
    void remap(const Region& r);
    void remap(Region::Kind kind);
    void selectCards(bool c1);
    const Region* regionAt(std::uint16_t a) const { return regions_[a >> 8]; }
    // The offset of `a` in the board's RAM or the display RAM; none where the
    // region has nothing.
    std::optional<std::size_t> ramOffset(const Region& r, std::uint16_t a) const;
    static std::optional<std::uint16_t> lcdOffset(const Region& r, std::uint16_t a);
    std::uint8_t peekSlow(std::uint16_t a) const;
    std::uint8_t readSlow(std::uint16_t a);
    void writeSlow(std::uint16_t a, std::uint8_t v);
    void writeRegister(const Region& r, std::uint8_t v);
    std::uint8_t& regRef(BoardSpec::Register r) { return registers_[static_cast<std::size_t>(r)]; }
    std::uint8_t strobeLines() const;
    void initRegisters();
    // The control port: the display (b0 DIS, b3 OFF), the buzzer and XOUT (b4-b6).
    void control(std::uint8_t v);
    // The computer's lines changed or are about to be read: the devices
    // catch up to now.
    void syncPort11();
    void drive(Port11Lines l);

    std::uint32_t cyclesPerSecond_;
    Sc61860 cpu_;
    Sc61860Lcd lcd_;
    Sc61860Keyboard keyboard_;
    Sc61860Buzzer buzzer_;
    std::uint64_t clock_ = 0;
    std::vector<Port11Device*> devices_;
    std::uint8_t ia_ = 0, ib_ = 0;   // the IA and IB latches as last put out
    Port11Lines lines_;
    bool ack_ = false;               // as last seen
    std::uint8_t pins_ = 0;          // the devices' data lines, as last seen

    const BoardSpec& spec_;
    std::uint32_t ramStart_;
    std::vector<std::uint8_t> ram_;
    std::vector<std::vector<std::uint8_t>> roms_;   // the banks, or the BASIC ROM
    RamCards cards_;
    std::array<std::uint8_t, BoardSpec::kRegisters> registers_{};
    std::array<const Region*, 256> regions_{};
    std::array<const std::uint8_t*, 256> readable_{};
    // The cards' pages with RAM bank C0 and with C1: the PC-1360's ROM switches
    // the bank around each byte of BASIC it reads from card C0.
    std::array<std::array<const std::uint8_t*, 256>, 2> cardPages_{};
    std::array<std::uint8_t*, 256> writable_{};
};

} // namespace c1403
