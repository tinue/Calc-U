#include "sessions/Glass.hpp"

#include <algorithm>
#include <cmath>
#include <variant>

namespace calcu::sessions {

namespace {

float published(float level, double exponent) {
    const double b = exponent == 1.0 ? level : std::pow(std::max(0.0f, level), exponent);
    return static_cast<float>(std::round(std::clamp(b, 0.0, 1.0) * 256.0) / 256.0);
}

} // namespace

void Glass::apply(machine::DisplayOutput& out, const machine::GlassResponse& r, machine::Seconds now) {
    auto* frame = std::get_if<machine::DotMatrixFrame>(&out.frame);
    if (!frame || frame->brightness.empty()) return;
    const bool fresh = !started_ || now < last_ || dots_.size() != frame->brightness.size() ||
                       indicators_.size() != out.indicators.size();
    const double dt = fresh ? 0.0 : (now - last_).count();
    const double on = r.tauOn > 0 ? 1.0 - std::exp(-dt / r.tauOn) : 1.0;
    const double off = r.tauOff > 0 ? 1.0 - std::exp(-dt / r.tauOff) : 1.0;
    auto follow = [&](float& level, float duty) {
        if (fresh) level = duty;
        else level += static_cast<float>((duty - level) * (duty > level ? on : off));
        return published(level, r.darknessExponent);
    };
    if (fresh) {
        dots_.assign(frame->brightness.size(), 0.0f);
        indicators_.assign(out.indicators.size(), -1.0f);
    }
    for (std::size_t i = 0; i < dots_.size(); ++i) frame->brightness[i] = follow(dots_[i], frame->brightness[i]);
    for (std::size_t i = 0; i < indicators_.size(); ++i) {
        auto& b = out.indicators[i].brightness;
        if (!b) continue;
        if (indicators_[i] < 0.0f) indicators_[i] = *b;   // a duty where there was none: start at it
        b = follow(indicators_[i], *b);
    }
    started_ = true;
    last_ = now;
}

} // namespace calcu::sessions
