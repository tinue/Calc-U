#pragma once
#include <string_view>

#include "machine/Ids.hpp"
#include "shell/DotMatrixLayout.hpp"

// The LCDs, one panel per layout group (the PC-1403H and the PC-1403, the
// PC-1401 and the PC-1402, the PC-1360), as every GUI draws it (the library's DotMatrixLcd, paintDotMatrix): the generator's dot grid
// and indicators
// (app/Faceplate1403Layout) in the units of the LCD rectangle, the art's
// own. The glass is the art's (the faceplate is drawn with the LCD off, its
// unlit dots and indicators included), so the panel's background is clear and
// only the lit dots and indicators are painted over it: the dots in the
// group's ink (app/Chrome1403), each indicator cut from the glass's segments'
// art, as the art draws it lit.

namespace c1403::lcd {

// A panel's colours (the chrome's `more`).
struct Colours {
    std::string_view glass;   // clear: the art shows
    std::string_view ink;     // a lit dot
};
inline constexpr Colours kPc1403Colours{"lcd-pc1403h", "lcd-pc1403h-ink"};
inline constexpr Colours kPc1401Colours{"lcd-pc1401", "lcd-pc1401-ink"};
inline constexpr Colours kPc1360Colours{"lcd-pc1360", "lcd-pc1360-ink"};

// The layout of the model's LCD, or null: the model has no faceplate here.
const calcu::shell::DotMatrixLayout* layoutFor(const calcu::machine::ModelId&);

// The PC-1403H's and the PC-1403's; the PC-1401's and the PC-1402's; the
// PC-1360's.
const calcu::shell::DotMatrixLayout& pc1403LcdLayout();
const calcu::shell::DotMatrixLayout& pc1401LcdLayout();
const calcu::shell::DotMatrixLayout& pc1360LcdLayout();

} // namespace c1403::lcd
