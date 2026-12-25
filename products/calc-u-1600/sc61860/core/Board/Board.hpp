#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Board/RamCards.hpp"
#include "Board/Sc61860Board.hpp"

// The board of a model, built from a description of its wiring: which
// address reaches what, how the keyboard is strobed, where the 11-pin port's
// lines are (BoardSpec). The boards' descriptions, with their sources, are in
// BoardSpecs.
//
// The address space is a table of 256 pages. A page of plain ROM or RAM has a
// pointer and costs a lookup; a page with a side effect (the display, the
// registers, writes to a card) has none and takes the slow path. remap() is the
// only place that sets the pointers: after everything that moves memory, a ROM
// bank, SLOT, port F's card bank, a card, the ROMs.

namespace c1403 {

struct BoardSpec {
    // What a register of the gate array holds.
    enum class Register : std::uint8_t {
        DataLines,   // b0-b3 the 11-pin data lines IO1, IO2, DOUT, DIN
        Busy,        // b0 the 11-pin BUSY
        Bank,        // the ROM bank
        Slot,        // how two RAM cards share their region (RamCards)
        Strobe,      // the key strobes
        Unused,
    };
    static constexpr std::size_t kRegisters = 6;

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
        // Register: which, the bits it keeps, and whether a read gives it back.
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
    bool resetClearsStrobes = false;   // the register's
    // A display RAM cell a cold start sets, by its address; 0: none.
    std::uint16_t coldCell = 0;
    std::uint8_t coldValue = 0;
};

class Board final : public Sc61860Board {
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

    void reset() override;
    void coldStart() override;
    std::uint8_t peek(std::uint16_t a, std::optional<std::uint8_t> bank = std::nullopt) const override;
    bool writable(std::uint16_t a) const override;
    bool ram(std::uint16_t a) const override;
    int banks() const override { return spec_.banks; }
    std::uint8_t firstBankLatch() const override { return spec_.firstBank; }
    std::uint8_t bankLatch() const override { return reg(BoardSpec::Register::Bank); }
    RamCards* cardSlots() override { return cards_.slotCount() ? &cards_ : nullptr; }

    // Sc61860Bus.
    std::uint8_t read(std::uint16_t a) override {
        const std::uint8_t* page = readable_[a >> 8];
        return page ? page[a & 0xFF] : readSlow(a);
    }
    void write(std::uint16_t a, std::uint8_t v) override {
        if (std::uint8_t* page = writable_[a >> 8]) page[a & 0xFF] = v;
        else writeSlow(a, v);
    }
    std::uint8_t inA() override;
    std::uint8_t inB() override;
    void outB(std::uint8_t v) override;
    void outC(std::uint8_t v) override { control(v); }
    void outF(std::uint8_t v) override;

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
