#pragma once

// A media place's lamp (a drive's, the tape's) on every GUI: lit while the
// place is in `media-activity` and at least kLampHoldMs after, in wall time,
// so a short access shows at any emulation speed and the lamp goes dark
// while the session pauses. It runs on the GUI's clock: mirrored in
// shellModel.js (calcuShellLamp).

namespace calcu::shell {

inline constexpr double kLampHoldMs = 250;

class LampHold {
public:
    // Whether the lamp is lit at `nowMs`, the place active or not.
    bool lit(bool active, double nowMs);
    // When it goes dark without another activity (a GUI looks again then).
    double offAt() const { return offAt_; }

private:
    double offAt_ = -1;
};

} // namespace calcu::shell
