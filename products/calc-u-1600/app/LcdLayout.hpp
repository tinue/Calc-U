#pragma once

#include <string_view>

#include "machine/Ids.hpp"
#include "shell/DotMatrixLayout.hpp"

// ── LCD panel layout ─────────────────────────────────────────────────────
//
// Where a GUI puts the dot matrix and the status indicators of the
// PC-1500 models' and PC-1600's LCDs, in units of the panel, and the names of
// the panel's colours in the chrome (app/SharpChrome). Measured on photos
// of the real displays; every GUI draws by it (the library's DotMatrixLcd,
// paintDotMatrix).
namespace cu1600::lcd {

// The panel's colours (the chrome's `more`): the PC-1500 models' and the
// PC-1600's glass, the ink of both.
inline constexpr std::string_view kPC1500Background = "lcd-pc1500";
inline constexpr std::string_view kPC1600Background = "lcd-pc1600";
inline constexpr std::string_view kInk = "lcd-ink";

// The LCD of `model`: a row of indicators above the dot matrix (156 x 7,
// the PC-1600's 156 x 32), each indicator cut out of the segments' art at
// its own place. DE/G/RAD read as one word by their places (DE+G = DEG,
// G+RAD = GRAD). The PC-1500 models' battery dot is always on (no data bit
// backs it).
const calcu::shell::DotMatrixLayout& layoutFor(const calcu::machine::ModelId& model);

} // namespace cu1600::lcd
