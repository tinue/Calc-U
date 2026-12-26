#pragma once

#include <string_view>

#include "machine/Ids.hpp"
#include "shell/DotMatrixLayout.hpp"

// ── LCD panel layout ─────────────────────────────────────────────────────
//
// Where a GUI puts the dot matrix and the status indicators of the
// PC-1500/1500A and PC-1600 LCDs, as fractions of the panel, and the names
// of the panel's colours in the chrome (app/SharpChrome). Hand-tuned
// against the real displays; every GUI draws by it (the library's
// DotMatrixLcd, paintDotMatrix).
namespace cu1600::lcd {

// The panel's colours (the chrome's `more`): the PC-1500/1500A and the
// PC-1600 glass, the ink of both.
inline constexpr std::string_view kPC1500Background = "lcd-pc1500";
inline constexpr std::string_view kPC1600Background = "lcd-pc1600";
inline constexpr std::string_view kInk = "lcd-ink";

// The LCD of `model`. The PC-1500/1500A: the indicator row above the dot
// matrix, each indicator cut out of the segments' art at its own place, the
// battery dot always on (no data bit backs it). The PC-1600: a fixed-legend status row above a
// 156 x 32 graphics area; S and BATT inverted, I/II/III share one position
// (the first lit one wins). DE/G/RAD read as one word (DE+G = DEG,
// G+RAD = GRAD), on the PC-1500 by their places.
const calcu::shell::DotMatrixLayout& layoutFor(const calcu::machine::ModelId& model);

} // namespace cu1600::lcd
