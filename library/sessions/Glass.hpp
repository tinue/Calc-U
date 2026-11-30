#pragma once
#include "machine/Descriptor.hpp"
#include "machine/Display.hpp"
#include "machine/EmulatedTime.hpp"
#include <vector>

// The glass of an LCD between the machine and the painters, run where the
// session publishes the display. A core whose brightness is the duty since
// its last reading (a display driven only for moments) gives a value that
// jumps from frame to frame; the liquid crystal does not. Per dot and per
// indicator the glass holds a level that follows the duty,
//
//   level += (duty - level) * (1 - e^(-dt / tau)),
//
// dt the emulated time since the last frame, tau the display's tauOn while
// the duty is above the level (darkening) and tauOff below it (clearing),
// and gives as brightness level^darknessExponent. No threshold: a dot is
// as dark as its level says. The published brightness is rounded to 1/256
// (what a painter's alpha resolves), so a settled display is the same frame
// again and is not sent anew.
//
// The first frame, a frame of another shape and one whose time is before
// the last start the levels at the duty as given. What is lit at the
// reading (`dots`, an indicator's `on`) stays as the machine gave it.

namespace calcu::sessions {

class Glass {
public:
    // `out` as the machine gave it at `now`; its brightness becomes the
    // glass's. Nothing changes for a frame without brightness.
    void apply(machine::DisplayOutput& out, const machine::GlassResponse& response, machine::Seconds now);
    // The next frame starts afresh (a new machine).
    void reset() { started_ = false; }

private:
    bool started_ = false;
    machine::Seconds last_{0};
    std::vector<float> dots_;
    std::vector<float> indicators_;   // per indicator of the output, in its order; < 0: none
};

} // namespace calcu::sessions
