#pragma once
#include <string_view>

#include "machine/Ids.hpp"
#include "shell/DotMatrixLayout.hpp"

// The LCDs, one panel per layout group (the PC-1403H and the PC-1403, the
// PC-1401 and the PC-1402), as every GUI draws it (the library's DotMatrixLcd, paintDotMatrix): the generator's dot grid
// and indicators
// (app/Faceplate1403Layout) in the units of the LCD rectangle, the art's
// own. The glass is the art's (the faceplate is drawn with the LCD off), so
// the panel's background is clear and only the lit dots and indicators are
// painted over it, in the colours of the generator's lit-LCD palette
// (app/Chrome1403).

namespace c1403::lcd {

// The panel's colours (the chrome's `more`).
inline constexpr std::string_view kGlass = "lcd-pc1403h";                     // clear: the art shows
inline constexpr std::string_view kInk = "lcd-pc1403h-ink";                   // a lit dot
inline constexpr std::string_view kIndicator = "lcd-pc1403h-indicator";       // a lit indicator
inline constexpr std::string_view kInvertedText = "lcd-pc1403h-inverted-text";   // the letter of an inverted one

// The layout of the model's LCD, or null: the model has no faceplate here.
const calcu::shell::DotMatrixLayout* layoutFor(const calcu::machine::ModelId&);

// The PC-1403H's and the PC-1403's; the PC-1401's and the PC-1402's.
const calcu::shell::DotMatrixLayout& pc1403LcdLayout();
const calcu::shell::DotMatrixLayout& pc1401LcdLayout();

} // namespace c1403::lcd
