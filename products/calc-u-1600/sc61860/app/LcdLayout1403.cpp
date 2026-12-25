#include "LcdLayout1403.hpp"

#include <string>

#include "Faceplate1403Layout.hpp"

namespace c1403::lcd {

namespace {

using calcu::shell::DotMatrixIndicator;
using calcu::shell::DotMatrixLayout;

DotMatrixLayout make(const calcu::shell::FaceplateLayout& art, const faceplate::Lcd& lcd, const Colours& colours) {
    const calcu::shell::KeyRect& r = art.lcdRect;
    DotMatrixLayout l;
    l.width = r.w;
    l.height = r.h;
    l.background = std::string(colours.glass);
    l.ink = std::string(colours.ink);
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

} // namespace

const DotMatrixLayout& pc1403LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1403Layout(), faceplate::pc1403Lcd(), kPc1403Colours);
    return l;
}

const DotMatrixLayout& pc1401LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1401Layout(), faceplate::pc1401Lcd(), kPc1401Colours);
    return l;
}

const DotMatrixLayout& pc1421LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1421Layout(), faceplate::pc1421Lcd(), kPc1421Colours);
    return l;
}

const DotMatrixLayout& pc1460LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1460Layout(), faceplate::pc1460Lcd(), kPc1460Colours);
    return l;
}

const DotMatrixLayout& pc1360LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1360Layout(), faceplate::pc1360Lcd(), kPc1360Colours);
    return l;
}

const DotMatrixLayout& pc1350LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1350Layout(), faceplate::pc1350Lcd(), kPc1350Colours);
    return l;
}

const DotMatrixLayout& pc1350jLcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1350jLayout(), faceplate::pc1350jLcd(), kPc1350Colours);
    return l;
}

const DotMatrixLayout& pc1261LcdLayout() {
    static const DotMatrixLayout l = make(faceplate::pc1261Layout(), faceplate::pc1261Lcd(), kPc1261Colours);
    return l;
}

std::vector<std::pair<std::string, calcu::shell::Colour>> chromeColours() {
    using calcu::shell::Colour;
    std::vector<std::pair<std::string, Colour>> out;
    const auto add = [&out](const Colours& names, const faceplate::LcdPalette& p) {
        out.push_back({std::string(names.glass), Colour{0, 0, 0, 0}});
        out.push_back({std::string(names.ink), Colour{p.dotOn.r, p.dotOn.g, p.dotOn.b, p.dotOn.a}});
    };
    add(kPc1403Colours, faceplate::pc1403Lcd().palette);
    add(kPc1401Colours, faceplate::pc1401Lcd().palette);
    add(kPc1421Colours, faceplate::pc1421Lcd().palette);
    add(kPc1460Colours, faceplate::pc1460Lcd().palette);
    add(kPc1360Colours, faceplate::pc1360Lcd().palette);
    add(kPc1350Colours, faceplate::pc1350Lcd().palette);
    add(kPc1261Colours, faceplate::pc1261Lcd().palette);
    return out;
}

} // namespace c1403::lcd
