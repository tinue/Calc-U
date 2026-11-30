// The display's glass (sessions/Glass): a display driven for 0.35 ms every
// 89 ms, read at 60 frames a second, gives a steady level with little
// ripple; a step darkens with tauOn and clears with tauOff; a frame
// without brightness stays as it is; a settled display is the same frame.
#include <algorithm>
#include <cmath>
#include <variant>

#include "TestHarness.hpp"
#include "sessions/Glass.hpp"
#include "sessions/LibraryTopics.hpp"

using calcu::machine::DisplayOutput;
using calcu::machine::DotMatrixFrame;
using calcu::machine::GlassResponse;
using calcu::machine::Seconds;
using calcu::sessions::Glass;

namespace {

constexpr double kFrame = 1.0 / 60;

// One dot and the indicator X, both at `duty`.
DisplayOutput frameAt(float duty) {
    DisplayOutput o;
    o.frame = DotMatrixFrame{1, 1, {std::uint8_t(duty >= 1.0f ? 1 : 0)}, {duty}};
    o.indicators = {{"X", duty >= 1.0f, duty}};
    return o;
}
float dot(const DisplayOutput& o) { return std::get<DotMatrixFrame>(o.frame).brightness[0]; }

// The share of [a, b) covered by pulses of `width` every `period` from 0.
double pulseDuty(double a, double b, double period, double width) {
    double on = 0;
    for (auto k = static_cast<long>(std::floor(a / period)); k * period < b; ++k)
        on += std::max(0.0, std::min(b, k * period + width) - std::max(a, k * period));
    return on / (b - a);
}

} // namespace

TEST(glass_holds_a_pulse_train_steady) {
    const GlassResponse r{0.03, 0.25, 0.5};
    Glass g;
    float lo = 2, hi = 0, sum = 0;
    int n = 0;
    for (int f = 0; f < 6 * 60; ++f) {
        const double a = f * kFrame;
        DisplayOutput o = frameAt(static_cast<float>(pulseDuty(a, a + kFrame, 0.089, 0.00035)));
        g.apply(o, r, Seconds(a + kFrame));
        CHECK_EQ(dot(o), *o.indicators[0].brightness);
        if (f < 5 * 60) continue;   // the last second
        lo = std::min(lo, dot(o));
        hi = std::max(hi, dot(o));
        sum += dot(o);
        ++n;
    }
    const float mean = sum / static_cast<float>(n);
    CHECK(lo > 0.0f);                    // never gone between the pulses
    CHECK(mean > 0.05f && mean < 0.25f); // faint
    CHECK((hi - lo) / mean < 0.25f);     // steady
}

TEST(glass_darkens_and_clears_with_its_time_constants) {
    const GlassResponse r{0.03, 0.25, 1.0};
    Glass g;
    DisplayOutput o = frameAt(0.0f);
    g.apply(o, r, Seconds(0));
    CHECK_EQ(dot(o), 0.0f);
    // Lit from now on: after tauOn, 1 - 1/e of the way.
    const int on = static_cast<int>(std::lround(r.tauOn / kFrame));
    for (int f = 1; f <= on; ++f) {
        o = frameAt(1.0f);
        g.apply(o, r, Seconds(f * kFrame));
    }
    const double tOn = on * kFrame;
    CHECK(std::abs(dot(o) - (1.0 - std::exp(-tOn / r.tauOn))) < 1.0 / 256);
    for (int f = on + 1; f <= 120; ++f) {
        o = frameAt(1.0f);
        g.apply(o, r, Seconds(f * kFrame));
    }
    CHECK_EQ(dot(o), 1.0f);
    // Dark from now on: after tauOff, 1/e of it left.
    const int off = static_cast<int>(std::lround(r.tauOff / kFrame));
    for (int f = 1; f <= off; ++f) {
        o = frameAt(0.0f);
        g.apply(o, r, Seconds((120 + f) * kFrame));
    }
    CHECK(std::abs(dot(o) - std::exp(-off * kFrame / r.tauOff)) < 1.0 / 256);
    CHECK_EQ(std::get<DotMatrixFrame>(o.frame).dots[0], 0);   // what is lit at the reading stays
}

TEST(glass_curve_and_its_first_frame) {
    Glass g;
    DisplayOutput o = frameAt(0.25f);
    g.apply(o, GlassResponse{0.03, 0.25, 0.5}, Seconds(1));
    CHECK_EQ(dot(o), 0.5f);   // the first frame starts at the duty, drawn through the curve
    // No time since: the level stays.
    o = frameAt(1.0f);
    g.apply(o, GlassResponse{0.03, 0.25, 0.5}, Seconds(1));
    CHECK_EQ(dot(o), 0.5f);
    // Time going back (another machine's): afresh.
    o = frameAt(1.0f);
    g.apply(o, GlassResponse{0.03, 0.25, 0.5}, Seconds(0.5));
    CHECK_EQ(dot(o), 1.0f);
}

TEST(glass_leaves_a_frame_without_brightness_alone) {
    Glass g;
    DisplayOutput o;
    o.frame = DotMatrixFrame{2, 1, {1, 0}, {}};
    o.indicators = {{"RUN", true, std::nullopt}};
    const DisplayOutput before = o;
    g.apply(o, GlassResponse{0.03, 0.25, 0.5}, Seconds(1));
    g.apply(o, GlassResponse{0.03, 0.25, 0.5}, Seconds(2));
    CHECK(calcu::sessions::sameDisplay(o, before));
    CHECK(!o.indicators[0].brightness);
}

TEST(glass_settles_into_the_same_frame) {
    const GlassResponse r{0.03, 0.25, 0.5};
    Glass g;
    DisplayOutput last;
    for (int f = 0; f < 120; ++f) {
        last = frameAt(1.0f);
        g.apply(last, r, Seconds(f * kFrame));
    }
    DisplayOutput next = frameAt(1.0f);
    g.apply(next, r, Seconds(120 * kFrame));
    CHECK(calcu::sessions::sameDisplay(last, next));
}
