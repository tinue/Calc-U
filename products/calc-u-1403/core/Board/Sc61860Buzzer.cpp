#include "Board/Sc61860Buzzer.hpp"

#include <algorithm>

namespace c1403 {

namespace {
// A piezo disc gives off next to nothing below its working range, the 2 and
// 4 kHz of its tones: a single edge, such as the last one of a toggled tone,
// is a short tick, not the thump the bare line would make. This high-pass
// leaves BEEP within a decibel.
constexpr calcu::machine::TransducerStage kPiezoStages[] = {
    {calcu::machine::TransducerStage::Kind::HighPass, 1000.0, 0.7071},
};
} // namespace

Sc61860Buzzer::Sc61860Buzzer(int sampleRate, std::uint32_t cyclesPerSecond)
    : half4kHz_(cyclesPerSecond / 8000), half2kHz_(cyclesPerSecond / 4000),
      toneGap_(std::uint64_t{cyclesPerSecond} * kToneGapMs / 1000) {
    if (sampleRate > 0) sampler_.emplace(static_cast<double>(cyclesPerSecond), calcu::machine::Transducer{kPiezoStages}, sampleRate);
}

void Sc61860Buzzer::setCode(std::uint8_t code, std::uint64_t clock) {
    advanceTo(clock);
    code &= 0x07;
    if (code == code_) return;
    levelHeard_ = clock - codeSince_ < toneGap_;
    codeSince_ = clock;
    code_ = code;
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
            const bool held = code_ == 1 || code_ == 5;
            sampler_->setLevel(high && (!held || levelHeard_));
            sampler_->advance(static_cast<std::uint32_t>(end - at_));
        }
        if (tap_) tap_(high, end - at_);
        at_ = end;
    }
}

} // namespace c1403
