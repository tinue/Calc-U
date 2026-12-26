#pragma once
#include <string>
#include <utility>
#include <vector>

#include "Faceplate1403Layout.hpp"
#include "machine/Ids.hpp"
#include "shell/Chrome.hpp"
#include "shell/DotMatrixLayout.hpp"

// The LCDs, one panel per layout group, as every GUI
// draws it (the library's DotMatrixLcd, paintDotMatrix): the generator's dot grid and indicators
// (app/Faceplate1403Layout) in the units of the LCD rectangle, the art's
// own. The glass is the art's (the faceplate is drawn with the LCD off, its
// unlit dots and indicators included), so the panel's background is clear and
// only the lit dots and indicators are painted over it: the dots in the
// group's ink (chromeColours), each indicator cut from the glass's segments'
// art, as the art draws it lit.

namespace c1403::lcd {

// Every panel's two colours by name, for the product's chrome, whatever the
// appearance: the glass clear, the ink the art's. Panels may share them.
std::vector<std::pair<std::string, calcu::shell::Colour>> chromeColours();

// The layout of the model's LCD, or null: the model has no faceplate here.
const calcu::shell::DotMatrixLayout* layoutFor(const calcu::machine::ModelId&);

// A glass's layout, made from the art's and the generator's.
calcu::shell::DotMatrixLayout make(const faceplate::Plate& plate);

} // namespace c1403::lcd
