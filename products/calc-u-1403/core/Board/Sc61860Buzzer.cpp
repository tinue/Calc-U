#include "Board/Sc61860Buzzer.hpp"

#include <algorithm>

namespace c1403 {

namespace {
// A piezo disc gives off next to nothing below its working range, the 2 and
// 4 kHz of its tones: a level held for a while, such as the 11-pin port's
// device select on Xout (PC-1403H: 70-90 ms high to probe the printer), is
// heard as a short tick, not the thump the bare line would make. A
// PC-1403H's click is 11 to 17 dB below BEEP in RMS (PC-1403-Ref
// PC-140x/PC-140x-Machine-Overview.md, Buzzer); this high-pass puts the
// emulated one there and leaves BEEP within a decibel.
constexpr calcu::machine::TransducerStage kPiezoStages[] = {
    {calcu::machine::TransducerStage::Kind::HighPass, 1000.0, 0.7071},
};
} // namespace

Sc61860Buzzer::Sc61860Buzzer(int sampleRate, std::uint32_t cyclesPerSecond)
    : half4kHz_(cyclesPerSecond / 8000), half2kHz_(cyclesPerSecond / 4000) {
    if (sampleRate > 0) sampler_.emplace(static_cast<double>(cyclesPerSecond), calcu::machine::Transducer{kPiezoStages}, sampleRate);
}

void Sc61860Buzzer::setCode(std::uint8_t code, std::uint64_t clock) {
    advanceTo(clock);
    code_ = static_cast<std::uint8_t>(code & 0x07);
}

void Sc61860Buzzer::setXin(bool high, std::uint64_t clock) {
    advanceTo(clock);
    xin_ = high;
}

bool Sc61860Buzzer::level(std::uint64_t clock) const {
    switch (code_) {
    case 1: case 5: return true;
    case 2: return (clock / half2kHz_) % 2 == 0;
    case 3: return (clock / half4kHz_) % 2 == 0;
    case 6: case 7: return xin_;
    default: return false;
    }
}

void Sc61860Buzzer::advanceTo(std::uint64_t clock) {
    if (clock <= at_) return;
    if (!sampler_ && !tap_) {
        at_ = clock;
        return;
    }
    const std::uint64_t half = code_ == 2 ? half2kHz_ : code_ == 3 ? half4kHz_ : 0;
    while (at_ < clock) {
        // To the next edge of a tone, else to `clock` at one level.
        const std::uint64_t end =
            std::min({clock, half ? (at_ / half + 1) * half : clock, at_ + std::uint64_t{UINT32_MAX}});
        const bool high = level(at_);
        if (sampler_) {
            sampler_->setLevel(high);
            sampler_->advance(static_cast<std::uint32_t>(end - at_));
        }
        if (tap_) tap_(high, end - at_);
        at_ = end;
    }
}

} // namespace c1403
