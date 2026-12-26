#include "LcdLayout1403.hpp"

#include <algorithm>
#include <string>

namespace c1403::lcd {

using calcu::shell::DotMatrixIndicator;
using calcu::shell::DotMatrixLayout;

DotMatrixLayout make(const faceplate::Plate& plate) {
    const faceplate::Lcd& lcd = plate.lcd;
    const calcu::shell::KeyRect& r = plate.layout.lcdRect;
    DotMatrixLayout l;
    l.width = r.w;
    l.height = r.h;
    l.background = plate.glassColour;
    l.ink = plate.inkColour;
    l.art = lcd.art.file;
    l.artScale = lcd.art.scale;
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
    if (g.lines > 1) {
        l.dots.cellRows = g.cellRows;
        l.dots.cellStrideY = g.lineStride;
    }
    l.dots.h = ((g.lines - 1) * g.lineStride + g.cellRows) * g.pitchY;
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
        ind.style = DotMatrixIndicator::Style::Art;
        l.indicators.push_back(std::move(ind));
    }
    return l;
}

std::vector<std::pair<std::string, calcu::shell::Colour>> chromeColours() {
    using calcu::shell::Colour;
    std::vector<std::pair<std::string, Colour>> out;
    for (const faceplate::Plate& p : faceplate::plates()) {
        const auto same = [&](const auto& c) { return c.first == p.glassColour; };
        if (std::any_of(out.begin(), out.end(), same)) continue;
        const faceplate::Rgba& ink = p.lcd.palette.dotOn;
        out.push_back({p.glassColour, Colour{0, 0, 0, 0}});
        out.push_back({p.inkColour, Colour{ink.r, ink.g, ink.b, ink.a}});
    }
    return out;
}

} // namespace c1403::lcd
