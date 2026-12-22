#pragma once
#include <cstdint>
#include <vector>

#include "Ce126p/Ce126pPaper.hpp"
#include "machine/Descriptor.hpp"
#include "paper/PaperOutput.hpp"
#include "peripherals/Controls.hpp"
#include "peripherals/TapeDeck.hpp"
#include "Port11/Ce126pWire.hpp"
#include "Port11/SelWire.hpp"

// The CE-126P printer on the 11-pin port (PC-1403-Ref Shared/CE-126P.md and
// Shared/11-Pin-Port.md, protocol 2 and "CE-126P print data"), in the place
// `printer`, with its cassette half.
//
// The port's side is Ce126pWire: it hands over the data bytes and the
// cassette remote (the motor runs or not). The ROM switches it on
// before a CSAVE and a CLOAD search and off after them and on BRK
// (PC-1403-Ref Shared/11-Pin-Port.md); a CE-126P clicks its relay at
// CSAVE's start and again at its end (observed on a PC-1403H).
//
// The PC-1261 selects with two lines, SEL1 and SEL2 (SelWire); while it does,
// Ce126pWire sees a port at rest. SEL1 is the remote then.
//
// The cassette: the recorder on the CE-126P's jacks (the library's
// TapeDeck). XOUT is its MIC: the tape records the line while the motor
// runs; its EAR is XIN. The tape's own format is the ROM's (PC-1403-Ref
// Shared/Tape-Format.md).
// While a line is printed or fed the wire is busy, and the ROM waits (no
// time-out while DIN is low, and the printer never raises DIN: no paper or
// head error is modelled).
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

class Ce126p final : public Port11Device, public calcu::paper::PaperOutputBase, private Ce126pWire::Link, private SelWire::Link {
public:
    static constexpr std::uint8_t kSelectTest = Ce126pWire::kSelectTest;
    static constexpr std::uint8_t kSelectPrinter = Ce126pWire::kSelectPrinter;
    static constexpr std::uint8_t kSelectRemoteOn = Ce126pWire::kSelectRemoteOn;
    static constexpr std::uint8_t kSelectRemoteOff = Ce126pWire::kSelectRemoteOff;
    static inline const calcu::machine::ControlId kFeed{"FEED"};
    static std::vector<calcu::machine::ControlDescriptor> controlDescriptors();

    explicit Ce126p(std::uint32_t cyclesPerSecond);   // the host board's clock
    Ce126p(const Ce126p&) = delete;
    Ce126p& operator=(const Ce126p&) = delete;

    // Port11Device
    void update(const Port11Lines& lines, std::uint64_t cycle) override {
        sel_.update(lines, cycle);
        wire_.update(sel_.active() ? Port11Lines{} : lines, cycle);
    }
    bool ack() const override { return wire_.ack() || sel_.ack(); }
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
    // Ce126pWire::Link
    void printed(std::uint8_t byte) override;
    void remote(bool on) override { deck_.setMotor(on); }
    // SelWire::Link
    void selected(SelWire::Mode mode) override { deck_.setMotor(mode == SelWire::Mode::Cassette); }
    void selPrinted(std::uint8_t byte) override { printed(SelWire::laterCode(byte)); }
    void selLost(std::uint8_t) override {}

    void printLine();
    void feed();
    void busyForLine();
    void feedTo(calcu::paper::Coord y);

    calcu::peripherals::ControlTable controls_;
    std::uint64_t lineCycles_;     // 1.25 s: 0.8 line/s
    std::uint64_t busyUntil_ = 0;
    std::vector<std::uint8_t> line_;
    calcu::paper::Coord standing_ = 0;
    calcu::peripherals::TapeDeck deck_;
    Ce126pWire wire_;
    SelWire sel_;
};

} // namespace c1403
