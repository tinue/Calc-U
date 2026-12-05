#include "Board1403/Buzzer1403.hpp"

#include <algorithm>

namespace c1403 {

namespace {
// Half a period in cycles of the board's clock.
constexpr std::uint64_t kHalf4kHz = kBoardCyclesPerSecond / 8000;
constexpr std::uint64_t kHalf2kHz = kBoardCyclesPerSecond / 4000;
} // namespace

Buzzer1403::Buzzer1403(int sampleRate) {
    if (sampleRate > 0) sampler_.emplace(static_cast<double>(kBoardCyclesPerSecond), calcu::machine::Transducer{}, sampleRate);
}

void Buzzer1403::setCode(std::uint8_t code, std::uint64_t clock) {
    advanceTo(clock);
    code_ = static_cast<std::uint8_t>(code & 0x07);
}

void Buzzer1403::setXin(bool high, std::uint64_t clock) {
    advanceTo(clock);
    xin_ = high;
}

bool Buzzer1403::level(std::uint64_t clock) const {
    switch (code_) {
    case 1: case 5: return true;
    case 2: return (clock / kHalf2kHz) % 2 == 0;
    case 3: return (clock / kHalf4kHz) % 2 == 0;
    case 6: case 7: return xin_;
    default: return false;
    }
}

void Buzzer1403::advanceTo(std::uint64_t clock) {
    if (clock <= at_) return;
    if (!sampler_ && !tap_) {
        at_ = clock;
        return;
    }
    const std::uint64_t half = code_ == 2 ? kHalf2kHz : code_ == 3 ? kHalf4kHz : 0;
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
