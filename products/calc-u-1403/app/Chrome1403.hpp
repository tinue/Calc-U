#pragma once
#include <string_view>
#include <vector>

#include "shell/Chrome.hpp"
#include "shell/FaceplateLayout.hpp"

// Calc-U-1403's look and layout values: one source for the Qt6 stylesheets
// and the Web page (the `chrome` of `c1403.shell-product`). A light set in
// the case's colours (the aluminium plate, the warm grey panels, the grey
// keys, the black and red print) and a dark one in the bezel's browns, as
// the faceplate generator paints them (faceplate/build_svg.py); the LCD's
// colours from its lit-LCD palette (app/Faceplate1403Layout, app/LcdLayout1403).

namespace c1403 {

namespace chrome {
inline constexpr std::string_view kKeyPressed = calcu::shell::colour::kKeyPressed;   // over a pressed key
} // namespace chrome

const calcu::shell::Chrome& chrome1403();
// Every name the GUIs use, for the tests (calcu::shell::checkChrome).
std::vector<std::string_view> chrome1403Names();

} // namespace c1403
