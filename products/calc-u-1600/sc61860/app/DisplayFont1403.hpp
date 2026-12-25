#pragma once
#include "Machine/Models1403.hpp"
#include "harness/DisplayText.hpp"

namespace c1403 {

// The displays' glyphs, from the ROMs' character generators (displayFont in
// Product1403): the PC-140x's and the PC-1261's 5 x 7, the PC-1360's and the
// PC-1350's 5 x 8 with the blank column their ROMs add. A font stays empty without its ROM.
struct DisplayFont1403 {
    calcu::harness::GlyphFont pc140x;
    calcu::harness::GlyphFont pc1360;
    calcu::harness::GlyphFont pc1350;
    calcu::harness::GlyphFont pc1261;
    const calcu::harness::GlyphFont& of(const calcu::machine::ModelId& m) const {
        return m.value == kPc1360 ? pc1360 : m.value == kPc1350 || m.value == kPc1350J ? pc1350 : m.value == kPc1261 ? pc1261 : pc140x;
    }
};

} // namespace c1403
