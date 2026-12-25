#pragma once
#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Faceplate1403Layout.hpp"
#include "machine/Ids.hpp"
#include "shell/Chrome.hpp"
#include "shell/DotMatrixLayout.hpp"

// The LCDs, one panel per layout group (the PC-1403H and the PC-1403, the
// PC-1401 and the PC-1402, the PC-1421, the PC-1460, the PC-1360, the PC-1350, the PC-1350J, the PC-1261), as every GUI
// draws it (the library's DotMatrixLcd, paintDotMatrix): the generator's dot grid and indicators
// (app/Faceplate1403Layout) in the units of the LCD rectangle, the art's
// own. The glass is the art's (the faceplate is drawn with the LCD off, its
// unlit dots and indicators included), so the panel's background is clear and
// only the lit dots and indicators are painted over it: the dots in the
// group's ink (chromeColours), each indicator cut from the glass's segments'
// art, as the art draws it lit.

namespace c1403::lcd {

// A panel's colours (the chrome's `more`).
struct Colours {
    std::string_view glass;   // clear: the art shows
    std::string_view ink;     // a lit dot
    const faceplate::Lcd& (*lcd)();   // whose palette has the ink
};
inline constexpr Colours kPc1403Colours{"lcd-pc1403h", "lcd-pc1403h-ink", faceplate::pc1403Lcd};
inline constexpr Colours kPc1401Colours{"lcd-pc1401", "lcd-pc1401-ink", faceplate::pc1401Lcd};
inline constexpr Colours kPc1421Colours{"lcd-pc1421", "lcd-pc1421-ink", faceplate::pc1421Lcd};
inline constexpr Colours kPc1460Colours{"lcd-pc1460", "lcd-pc1460-ink", faceplate::pc1460Lcd};
inline constexpr Colours kPc1360Colours{"lcd-pc1360", "lcd-pc1360-ink", faceplate::pc1360Lcd};
inline constexpr Colours kPc1350Colours{"lcd-pc1350", "lcd-pc1350-ink", faceplate::pc1350Lcd};   // and the PC-1350J's
inline constexpr Colours kPc1261Colours{"lcd-pc1261", "lcd-pc1261-ink", faceplate::pc1261Lcd};
inline constexpr std::array kPanelColours{kPc1403Colours, kPc1401Colours, kPc1421Colours, kPc1460Colours, kPc1360Colours, kPc1350Colours, kPc1261Colours};

// Every panel's two colours by name, for the product's chrome, whatever the
// appearance: the glass clear, the ink the art's.
std::vector<std::pair<std::string, calcu::shell::Colour>> chromeColours();

// The layout of the model's LCD, or null: the model has no faceplate here.
const calcu::shell::DotMatrixLayout* layoutFor(const calcu::machine::ModelId&);

// A glass's layout, made from the art's and the generator's.
calcu::shell::DotMatrixLayout make(const calcu::shell::FaceplateLayout& art, const faceplate::Lcd& lcd, const Colours& colours);

// The one layout of a glass, made on its first use (the table in Faceplates1403.cpp).
template <const calcu::shell::FaceplateLayout& (*Art)(), const faceplate::Lcd& (*Lcd)(), const Colours& C>
const calcu::shell::DotMatrixLayout& layoutOf() {
    static const calcu::shell::DotMatrixLayout l = make(Art(), Lcd(), C);
    return l;
}

} // namespace c1403::lcd
