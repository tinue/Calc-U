#pragma once
#include <cstdint>

#include "Port11/Port11.hpp"

// The CE-126P's side of the port as the PC-1245 to PC-1262 use it (PC-1403-Ref
// Shared/11-Pin-Port.md, protocol 1): two lines of their own select, not a code on XOUT.
//   SEL1  pin 11, IO1 of the later computers      SEL2  pin 10, IO2 of the later ones
//   SEL2 alone: the printer. SEL1 alone: the cassette, for as long as it is high.
//   Both: ACL, which drops a byte begun. The ROM looks for the printer with a single BUSY
//   pulse between two ACL [ROM:pc1261/bas-1261.rom@CBDC].
// A byte is the later computers': LSB first, DOUT taken at BUSY's rise, ACK follows BUSY,
// and ACK that stays high lets the computer wait.
//
// A PC-1403 puts nibbles for the drive on the same two lines. What tells them apart is time:
// it raises BUSY less than 0.5 ms after a nibble, the older ones 0.9 ms or more after a
// SEL [ROM:pc1261/cpu-1261.rom@097C]. So a SEL counts once it stood for 0.65 ms with BUSY
// low, and from then on until both lines are low.

namespace c1403 {

class SelWire {
public:
    static constexpr std::uint8_t kSel1 = kIo1, kSel2 = kIo2;
    enum class Mode : std::uint8_t { Off = 0, Cassette = kSel1, Printer = kSel2, Clear = kSel1 | kSel2 };

    class Link {
    public:
        virtual void selected(Mode mode) = 0;
        virtual void selPrinted(std::uint8_t byte) = 0;
        // The computer left in the middle of a byte.
        virtual void selLost(std::uint8_t bits) = 0;

    protected:
        ~Link() = default;
    };

    SelWire(Link& link, std::uint32_t ticksPerSecond)
        : link_(link), standsTicks_(static_cast<std::uint64_t>(ticksPerSecond) * 65 / 100'000) {}

    // Time has come to `now`, and the computer's lines are `lines` from then
    // on. `foreign`: the data lines carry something else, the drive's nibble.
    void update(const Port11Lines& lines, std::uint64_t now, bool foreign = false) {
        now_ = now;
        step(lines_, foreign);   // what was due, with the lines as they were
        lines_ = lines;
        step(lines_, foreign);
    }

    // `ticks` went by since the last update, the lines as they were: a SEL
    // counts by time alone, and a cassette's leader changes no line.
    void passed(std::uint64_t ticks) {
        now_ += ticks;
        if (stands_) step(lines_, false);
    }

    // The port is an older computer's: nothing on it is for the other devices.
    bool active() const { return mode_ != Mode::Off; }
    bool cassetteOn() const { return mode_ == Mode::Cassette; }
    bool ack() const { return ack_; }
    std::uint64_t now() const { return now_; }   // the clock at the last update
    // Not ready for a byte until then. It never holds the first one after a select: ACK high
    // there means to the ROM that there is no printer.
    void busyUntil(std::uint64_t until) { busyUntil_ = until; }

    // The older computers send 30 for the digit 0 and 4F for the letter O,
    // the later ones F0 and 30 (PC-1403-Ref Shared/CE-126P.md): `byte` as a
    // later one sends it.
    static constexpr std::uint8_t laterCode(std::uint8_t byte) {
        return byte == 0x30 ? 0xF0 : byte == 0x4F ? 0x30 : byte;
    }

private:
    void step(const Port11Lines& lines, bool foreign) {
        const auto sel = static_cast<Mode>(lines.data & (kSel1 | kSel2));
        if (mode_ == Mode::Off) {
            if (sel == Mode::Off || lines.busy || foreign) {
                stands_ = false;
                return;
            }
            if (!stands_) {
                stands_ = true;
                since_ = now_;
            }
            if (now_ - since_ < standsTicks_) return;
        }
        if (sel != mode_) {
            if (bits_ && sel != Mode::Clear) link_.selLost(bits_);
            mode_ = sel;
            stands_ = held_ = printed_ = false;
            bits_ = byte_ = 0;
            link_.selected(sel);
        }
        if (mode_ == Mode::Printer) bit(lines);
        ack_ = mode_ == Mode::Printer && (held_ || (printed_ && now_ < busyUntil_));
    }

    void bit(const Port11Lines& lines) {
        if (lines.busy && !held_) {
            if (lines.data & kDout) byte_ = static_cast<std::uint8_t>(byte_ | 1u << bits_);
            ++bits_;
            held_ = true;
        } else if (!lines.busy && held_) {
            held_ = false;
            if (bits_ < 8) return;
            const std::uint8_t byte = byte_;
            bits_ = byte_ = 0;
            printed_ = true;
            link_.selPrinted(byte);
        }
    }

    Link& link_;
    std::uint64_t standsTicks_;
    Mode mode_ = Mode::Off;
    Port11Lines lines_;
    std::uint64_t now_ = 0;
    bool stands_ = false;       // a SEL is high and does not count yet
    std::uint64_t since_ = 0;   // since then
    bool held_ = false;         // BUSY is high for the bit now
    bool printed_ = false;      // a byte since the select
    std::uint8_t bits_ = 0, byte_ = 0;
    bool ack_ = false;
    std::uint64_t busyUntil_ = 0;
};

} // namespace c1403
