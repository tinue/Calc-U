#include "LcdLayout1403.hpp"

#include <string>

#include "Faceplate1403Layout.hpp"
#include "Machine/Catalogue1403.hpp"

namespace c1403::lcd {

namespace {

using calcu::shell::DotMatrixIndicator;
using calcu::shell::DotMatrixLayout;

bool inverted(const faceplate::LcdPalette& p, std::string_view name) {
    for (std::size_t i = 0; i < p.invertedCount; ++i)
        if (name == p.inverted[i]) return true;
    return false;
}

DotMatrixLayout make(const calcu::shell::FaceplateLayout& art, const faceplate::Lcd& lcd) {
    const calcu::shell::KeyRect& r = art.lcdRect;
    DotMatrixLayout l;
    l.width = r.w;
    l.height = r.h;
    l.background = std::string(kGlass);
    l.ink = std::string(kInk);
    l.fontSize = lcd.font.size;
    l.fontWeight = lcd.font.weight;
    // The generator places a dot's top-left corner; the library centres the
    // dot in its pitch cell, so the cells start half the gap earlier.
    const faceplate::DotGrid& g = lcd.dots;
    l.dots.x = g.x0 - (g.pitchX - g.dotW) / 2 - r.x;
    l.dots.y = g.y0 - (g.pitchY - g.dotH) / 2 - r.y;
    l.dots.pitchX = g.pitchX;
    l.dots.pitchY = g.pitchY;
    l.dots.dotW = g.dotW;
    l.dots.dotH = g.dotH;
    l.dots.cellColumns = g.cellColumns;
    l.dots.cellStride = g.cellStride;
    l.dots.w = ((g.cells - 1) * g.cellStride + g.cellColumns) * g.pitchX;
    l.dots.h = g.cellRows * g.pitchY;
    for (std::size_t i = 0; i < lcd.indicatorCount; ++i) {
        const faceplate::Indicator& s = lcd.indicators[i];
        DotMatrixIndicator ind;
        ind.kind = DotMatrixIndicator::Kind::Flag;
        ind.names = {s.name};
        ind.caption = s.caption;
        ind.x = s.x - r.x;
        ind.y = s.y - r.y;
        ind.w = s.w;
        ind.h = s.h;
        ind.align = DotMatrixIndicator::Align::Centre;
        ind.fitWidth = lcd.font.stretched;
        ind.colour = std::string(kIndicator);
        if (std::string_view(s.caption).empty()) {
            ind.style = DotMatrixIndicator::Style::Bar;
        } else if (inverted(lcd.palette, s.name)) {
            ind.style = DotMatrixIndicator::Style::Inverted;
            ind.textColour = std::string(kInvertedText);
        }
        l.indicators.push_back(std::move(ind));
    }
    return l;
}

} // namespace

const DotMatrixLayout& pc1403LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1403Layout(), faceplate::pc1403Lcd());
    return l;
}

const DotMatrixLayout& pc1401LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1401Layout(), faceplate::pc1401Lcd());
    return l;
}

const DotMatrixLayout* layoutFor(const calcu::machine::ModelId& m) {
    if (m.value == kPc1403H || m.value == kPc1403) return &pc1403LcdLayout();
    if (m.value == kPc1401 || m.value == kPc1402) return &pc1401LcdLayout();
    return nullptr;
}

} // namespace c1403::lcd
