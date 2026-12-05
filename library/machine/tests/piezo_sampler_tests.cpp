// machine/PiezoSampler on its own (no transducer): pitch, the DC blocker,
// edges inside a sample, the ring's overflow.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "TestHarness.hpp"
#include "machine/PiezoSampler.hpp"
#include "testing/Tone.hpp"

using calcu::machine::PiezoSampler;
using calcu::testing::ToneStats;

namespace {

constexpr int kRate = PiezoSampler::kDefaultSampleRate;
constexpr std::int16_t kAudible = 2000;

std::vector<std::int16_t> drainAll(PiezoSampler& s) {
    std::vector<std::int16_t> out(s.available());
    out.resize(s.drain(out.data(), out.size()));
    return out;
}

bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance * b; }

ToneStats analyse(const std::vector<std::int16_t>& pcm) { return calcu::testing::analyseTone(pcm, kRate, kAudible); }

// A square wave of known period, in CPU cycles, comes out at that pitch.
TEST(test_square_wave_pitch) {
    const double cpuHz = 1300000.0;
    PiezoSampler s(cpuHz);
    const uint32_t halfPeriod = 650; // 1000 Hz
    bool level = false;
    for (int i = 0; i < 2000; ++i) { // 1 s
        level = !level;
        s.setLevel(level);
        s.advance(halfPeriod);
    }
    ToneStats t = analyse(drainAll(s));
    CHECK(near(t.hz, 1000.0, 0.01));
    CHECK(near(static_cast<double>(t.audibleSamples), kRate, 0.01));
}

// A line parked high (the ROM's idle level) decays to silence: the DC
// blocker stands in for the piezo's AC coupling.
TEST(test_constant_level_decays_to_silence) {
    PiezoSampler s(3580000.0);
    s.setLevel(true);
    s.advance(3580000); // 1 s
    std::vector<int16_t> pcm = drainAll(s);
    CHECK(pcm.size() + 1 >= static_cast<size_t>(kRate)); // fractional-accumulator rounding
    CHECK(!pcm.empty() && pcm.front() > kAudible);   // the step itself
    CHECK(!pcm.empty() && std::abs(pcm.back()) < 50); // ...gone within 1 s
}

// An edge halfway through a sample interval yields the proportional
// average, not a hard 0 or 1.
TEST(test_mid_sample_edge_is_averaged) {
    const double cpuHz = 48000.0 * 100; // exactly 100 cycles per sample
    PiezoSampler s(cpuHz);
    s.setLevel(false);
    s.advance(100);
    s.setLevel(true);
    s.advance(50);
    s.setLevel(false);
    s.advance(50);
    std::vector<int16_t> pcm = drainAll(s);
    CHECK(pcm.size() == 2);
    // Full-scale step through the DC blocker is 0.6 * 32767; half of that.
    CHECK(pcm.size() == 2 && std::abs(pcm[1] - 9830) < 50);
}

// The ring keeps only the newest ~1 s when nobody drains it.
TEST(test_overflow_keeps_newest) {
    PiezoSampler s(48000.0); // 1 cycle per sample
    s.advance(kRate + 500);
    CHECK(s.available() == static_cast<size_t>(kRate));
    s.discard();
    CHECK(s.available() == 0);
}

} // namespace
