#pragma once
#include <array>
#include <vector>

// The 12-digit LED display's shapes and colours, shared so every frontend
// draws the same digits; a frontend only fills them. See
// docs/developer/App-Layer.md § "LED Display Rendering".
//
// Coordinates are in one digit cell (origin top-left, width w, height h), the
// digits' slant included. Cell i (0 = rightmost) sits at x = (11 − i) × w;
// cell 11 also carries the "C" annunciator.

namespace cu59 {

enum class LedStyle { Modernized = 0, Classic = 1 };  ///< [display] led-style (app/Settings.hpp)

struct LedPoint { double x, y; };
struct LedColour { double r, g, b; };
using LedShape = std::vector<LedPoint>;   ///< a closed convex polygon

/// What lights up as one: its shapes, and the shapes to blur for the glow
/// under them. All polygons turn the same way: filled as one path by the
/// non-zero winding rule, overlapping ones count once.
struct LedPart { std::vector<LedShape> shapes, glow; };

struct LedGeometry {
    std::array<LedPart, 7> segments;   ///< A–G (bit 0–6)
    LedPart decimalPoint;              ///< the same in every style
    LedColour active, glow;
    LedColour inactive{};
    double inactiveAlpha = 0;          ///< 0: an unlit segment does not show
    double glowBlur, glowOpacity;      ///< blur: the Gaussian's standard deviation
    double bloomBlur = 0;              ///< a second, tighter glow at full opacity; 0: none
};

/// Modernized: one hexagonal chamfered polygon per segment. Classic: the LED
/// chips of a TI-59, each segment a row of separate bars.
LedGeometry ledGeometry(LedStyle style, double w, double h);

/// Display background (dark red-black).
inline constexpr LedColour kLedBackground{0.05, 0.0, 0.0};

} // namespace cu59
