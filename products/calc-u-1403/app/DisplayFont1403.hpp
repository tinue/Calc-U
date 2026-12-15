#pragma once
#include "harness/DisplayText.hpp"

namespace c1403 {

// The displays' glyphs, from the ROMs' character generators (displayFont in
// Product1403): the PC-140x's 5 x 7, the PC-1360's 5 x 8 with the blank
// column its ROM adds. A font stays empty without its ROM.
struct DisplayFont1403 {
    calcu::harness::GlyphFont pc140x;
    calcu::harness::GlyphFont pc1360;
};

} // namespace c1403
