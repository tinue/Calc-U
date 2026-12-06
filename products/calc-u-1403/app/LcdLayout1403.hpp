#pragma once
#include <string_view>

#include "machine/Ids.hpp"
#include "shell/DotMatrixLayout.hpp"

// The LCDs, one panel per layout group (the PC-1403H and the PC-1403, the
// PC-1401 and the PC-1402), as every GUI draws it (the library's DotMatrixLcd, paintDotMatrix): the generator's dot grid
// and indicators
// (app/Faceplate1403Layout) in the units of the LCD rectangle, the art's
// own. The glass is the art's (the faceplate is drawn with the LCD off, its
// unlit dots and indicators included), so the panel's background is clear and
// only the lit dots and indicators are painted over it, in the colours of the
// group's lit-LCD palette (app/Chrome1403): the two glasses have their own ink.

namespace c1403::lcd {

// A panel's colours (the chrome's `more`).
struct Colours {
    std::string_view glass;          // clear: the art shows
    std::string_view ink;            // a lit dot
    std::string_view indicator;      // a lit indicator
    std::string_view invertedText;   // the letter of an inverted one
};
inline constexpr Colours kPc1403Colours{"lcd-pc1403h", "lcd-pc1403h-ink", "lcd-pc1403h-indicator",
                                        "lcd-pc1403h-inverted-text"};
inline constexpr Colours kPc1401Colours{"lcd-pc1401", "lcd-pc1401-ink", "lcd-pc1401-indicator",
                                        "lcd-pc1401-inverted-text"};

// The layout of the model's LCD, or null: the model has no faceplate here.
const calcu::shell::DotMatrixLayout* layoutFor(const calcu::machine::ModelId&);

// The PC-1403H's and the PC-1403's; the PC-1401's and the PC-1402's.
const calcu::shell::DotMatrixLayout& pc1403LcdLayout();
const calcu::shell::DotMatrixLayout& pc1401LcdLayout();

} // namespace c1403::lcd
