#pragma once
#include <cstdint>
#include <vector>

#include "Board1403/Port11.hpp"
#include "Board1403/Port11Select.hpp"
#include "Ce126p/Ce126pPaper.hpp"
#include "machine/Descriptor.hpp"
#include "paper/PaperOutput.hpp"
#include "peripherals/Controls.hpp"
#include "peripherals/TapeDeck.hpp"

// The CE-126P printer on the 11-pin port (PC-1403-Ref Shared/CE-126P.md and
// Shared/11-Pin-Port.md, protocol 2 and "CE-126P print data"), in the place
// `printer`, with its cassette half.
//
// Select (Port11Select, started by XOUT alone: the PC-1401's ROM holds DOUT
// low, bas-1401.rom@A875): 0F gets the answer the ROM's printer test waits
// for on the PC-1403 (ACK high from XOUT's fall for 8 ms; the PC-1401 awaits
// none); after 20 the data
// bytes follow, with no answer; 10 latches the cassette remote (the motor
// runs), 00 releases it; other codes are other devices'. The ROM sends 10
// before a CSAVE and a CLOAD search, 00 after them and on BRK
// (PC-1403-Ref Shared/11-Pin-Port.md); a CE-126P clicks its relay at
// CSAVE's start and again at its end (observed on a PC-1403H).
//
// The cassette: the recorder on the CE-126P's jacks (the library's
// TapeDeck). XOUT is its MIC: the tape records the line while the motor
// runs; its EAR is XIN. The tape's own format is the ROM's (PC-1403-Ref
// Shared/Tape-Format.md).
// A data byte: 8 bits LSB first; per bit DOUT taken at BUSY high, ACK high,
// ACK low at BUSY low. ACK low is "ready": while a line is printed or fed
// ACK stays high, and the ROM waits (no time-out while DIN is low, and the
// printer never raises DIN: no paper or head error is modelled).
//
// The line: the codes up to 0D, 24 positions, more dropped (what the real
// printer does with them is open: the ROM always sends 24). 0D prints it:
// the text at once, the dots, the paper fed one line, busy for
// 1.25 s (about 0.8 line/s). 0E and 0F (both sent by the ROM, meaning
// unknown) do nothing. 08 and 0A take a position and print nothing; 0A first
// feeds an empty line, as a test print showed (the two characters it made
// disappear from the line are not modelled). The FEED key feeds one line
// per press, busy for the same time.
// Everything runs on the host board's clock.

namespace c1403 {

class Ce126p final : public Port11Device, public calcu::paper::PaperOutputBase {
public:
    static constexpr std::uint8_t kSelectTest = 0x0F;      // answer required
    static constexpr std::uint8_t kSelectPrinter = 0x20;   // data bytes follow
    static constexpr std::uint8_t kSelectRemoteOn = 0x10;  // the cassette's motor runs
    static constexpr std::uint8_t kSelectRemoteOff = 0x00;
    static inline const calcu::machine::ControlId kFeed{"FEED"};
    static std::vector<calcu::machine::ControlDescriptor> controlDescriptors();

    explicit Ce126p(std::uint32_t cyclesPerSecond);   // the host board's clock
    Ce126p(const Ce126p&) = delete;
    Ce126p& operator=(const Ce126p&) = delete;

    // Port11Device
    void update(const Port11Lines& lines, std::uint64_t cycle) override;
    bool ack() const override { return ack_ || select_.ack(); }
    std::uint8_t data() const override { return 0; }
    void tapeOut(bool level, std::uint64_t cycles) override;
    bool xin(std::uint64_t after) const override { return deck_.inputLevelAfter(after); }

    calcu::peripherals::TapeDeck& deck() { return deck_; }
    const calcu::peripherals::TapeDeck& deck() const { return deck_; }

    // PaperOutput
    const calcu::paper::PaperDescription& description() const override { return ce126ppaper::description(); }
    calcu::paper::Coord standing() const override { return standing_; }

    calcu::peripherals::ControlTable& controls() { return controls_; }
    // The codes of the line not yet printed.
    const std::vector<std::uint8_t>& line() const { return line_; }

private:
    enum class State {
        Idle,     // the select (select_)
        Answer,   // ACK high until answerEnd_
        Data,     // bytes, a bit at each BUSY rise
    };

    void timed(std::uint64_t cycle);
    void received(std::uint8_t byte);
    void printLine();
    void feed();
    void feedTo(calcu::paper::Coord y);

    calcu::peripherals::ControlTable controls_;
    std::uint64_t answerCycles_;   // 8 ms
    std::uint64_t lineCycles_;     // 1.25 s: 0.8 line/s
    Port11Select select_{false};
    State state_ = State::Idle;
    Port11Lines lines_;
    bool ack_ = false;
    std::uint64_t now_ = 0;
    std::uint64_t answerEnd_ = 0;
    std::uint64_t busyUntil_ = 0;
    bool held_ = false;   // BUSY high seen for the bit now
    int bits_ = 0;
    std::uint8_t byte_ = 0;
    std::vector<std::uint8_t> line_;
    calcu::paper::Coord standing_ = 0;
    calcu::peripherals::TapeDeck deck_;
};

} // namespace c1403
