#pragma once
#include <algorithm>

// The calculator's own volume: what the audio sink gets of the machine's
// sound, so it does not play at the platform's full volume. Recorders (the
// harness's `audio`) always get the machine's sound as made.

namespace calcu::sessions {

inline constexpr int kVolumeMax = 100;

// The sink's amplitude factor for a volume of 0 (off) to 100 (as made). The
// square follows loudness more evenly than a straight line: 50 is about
// -12 dB.
inline double volumeGain(int percent) {
    const double v = std::clamp(percent, 0, kVolumeMax) / double(kVolumeMax);
    return v * v;
}

} // namespace calcu::sessions
