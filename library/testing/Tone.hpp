#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <vector>

// What a chunk of buzzer sound sounds like: how long it is audible and at
// what pitch. The pitch comes from counting zero crossings (with
// hysteresis) between the first and last audible samples, so it measures
// the square wave's fundamental without depending on its amplitude.

namespace calcu::testing {

struct ToneStats {
    std::size_t audibleSamples = 0;   // first..last audible sample, inclusive
    double hz = 0.0;
    double periods = 0.0;             // full square-wave cycles seen
};

// `audible`: the least level that counts, well above the DC blocker's decay tail.
inline ToneStats analyseTone(const std::vector<std::int16_t>& pcm, int sampleRate, std::int16_t audible = 2000) {
    ToneStats t;
    std::size_t first = pcm.size(), last = 0;
    for (std::size_t i = 0; i < pcm.size(); ++i) {
        if (std::abs(pcm[i]) >= audible) {
            if (first == pcm.size()) first = i;
            last = i;
        }
    }
    if (first == pcm.size()) return t;
    t.audibleSamples = last - first + 1;
    int sign = pcm[first] >= 0 ? 1 : -1;
    std::size_t crossings = 0, firstCrossing = 0, lastCrossing = 0;
    for (std::size_t i = first; i <= last; ++i) {
        bool crossed = false;
        if (sign > 0 && pcm[i] < -audible / 2) { sign = -1; crossed = true; }
        else if (sign < 0 && pcm[i] > audible / 2) { sign = 1; crossed = true; }
        if (crossed) {
            if (crossings++ == 0) firstCrossing = i;
            lastCrossing = i;
        }
    }
    // Pitch from the span between the first and last crossing, so the DC
    // blocker's decay tail after the last edge doesn't dilute it.
    t.periods = crossings / 2.0;
    if (crossings > 2)
        t.hz = ((crossings - 1) / 2.0) / (static_cast<double>(lastCrossing - firstCrossing) / sampleRate);
    return t;
}

} // namespace calcu::testing
