#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>

#include "Port11/Port11.hpp"
#include "machine/PiezoSampler.hpp"

// Xout, the buzzer's line: the control port's BZ1-BZ3 (5F b4-b6) choose it
// (PC-1403-Ref CPU/SC61860-IO-and-Timers.md, Control port):
//   000, 100  low          010  2 kHz        11x  Xin passed through
//   001, 101  high         011  4 kHz
// The tones come from the CPU itself: the ROM writes 5F once and the tone
// runs until the next write (BEEP: 30 for about 0.2 s, then 00). At
// 256 000 cycles per second (PC-1403), 4 kHz is a period of 64 cycles, 2 kHz
// one of 128. Where in its period a tone starts is not known; here the
// periods run on the board's clock. On the PC-1401 (192 000 cycles per
// second) the tones are taken to be the same 2 and 4 kHz, as its tapes are
// the PC-1403's; whether its CPU divides them so is not measured.
//
// What is heard is not all of the line: the 11-pin port's device select also
// runs over Xout, as a level held high (the ROM holds it 5 to 101 ms with a
// CE-126P or CE-140F). The original ticks faintly at each; here a held level
// stays out of the sound, so printing and disk access make none and no host
// opens its audio device for them. Heard are the tones, Xin passed through
// (a tape being read) and a level toggled as a tone by machine code: a change
// within kToneGapMs of the one before. The tap gets the whole line.
//
// The board tells each write of 5F (setCode) and the time that passed
// (advanceTo); the buzzer's sound is the library's PiezoSampler over that
// line, through one high-pass for the piezo disc (Sc61860Buzzer.cpp).
// The same line is the 11-pin port's XOUT, the tape out: a tap
// (setTap) gets it piece by piece, each at one level.

namespace c1403 {

class Sc61860Buzzer {
public:
    // On the board's clock, `cyclesPerSecond`. `sampleRate`: the sound's
    // samples per second; 0: no sound is made (the line is still followed).
    explicit Sc61860Buzzer(int sampleRate, std::uint32_t cyclesPerSecond);

    // Levels that change within this are a tone (above some 170 Hz).
    static constexpr int kToneGapMs = 3;

    // BZ1-BZ3 (0-7) as written to 5F at `clock`.
    void setCode(std::uint8_t code, std::uint64_t clock);
    // Xin's level, for 11x, from `clock` on.
    void setXin(bool high, std::uint64_t clock);
    // The line up to `clock`, into the sound and the tap.
    void advanceTo(std::uint64_t clock);
    // Where the line goes besides the sound: `level` held for `cycles`.
    void setTap(std::function<void(bool level, std::uint64_t cycles)> tap) { tap_ = std::move(tap); }

    std::uint8_t code() const { return code_; }
    // 010 or 011: a tone sounds (BEEP, a tape being written).
    bool toneOn() const { return code_ == 2 || code_ == 3; }
    // Xout at `clock` (at or after the last advanceTo).
    bool level(std::uint64_t clock) const;

    // The sound so far, at the sample rate; 0 without sound.
    std::size_t take(std::int16_t* out, std::size_t max) { return sampler_ ? sampler_->drain(out, max) : 0; }
    calcu::machine::PiezoSampler* sampler() { return sampler_ ? &*sampler_ : nullptr; }

private:
    std::uint64_t half4kHz_, half2kHz_;   // half a period in cycles of the board's clock
    std::uint64_t toneGap_;               // kToneGapMs in the same
    std::uint8_t code_ = 0;
    bool xin_ = false;
    std::uint64_t codeSince_ = 0;    // when code_ last changed
    bool levelHeard_ = false;        // a high level of code_ is part of a toggled tone
    std::uint64_t at_ = 0;   // the line is in the sound up to here
    std::optional<calcu::machine::PiezoSampler> sampler_;
    std::function<void(bool, std::uint64_t)> tap_;
};

} // namespace c1403
