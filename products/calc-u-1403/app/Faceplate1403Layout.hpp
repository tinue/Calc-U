#pragma once
#include <cstddef>
#include <cstdint>

#include "shell/FaceplateLayout.hpp"

// The faceplate of the PC-1403H and the PC-1403 (faceplate/pc1403h.png and
// pc1403.png, which differ only in their print) as data, in the art's own
// units (2576 x 1150): the image size, the LCD rectangle, the key wells
// by the core's key ids (Keyboard1403) and the POWER switch (the machine's
// control `power`, drawn ON; faceplate/pc1403h-power-off.png at OFF) as the
// library's faceplate layout; the LCD as the generator draws it: the dot
// grid, the indicators by the core's indicator names (Lcd1403) with their
// captions and font, and the lit-LCD palette.
// Faceplate1403Layout.cpp is written by faceplate/keys.py from the
// generator; the CTest CalcU1403FaceplateKeys keeps the two equal.
// app/LcdLayout1403 makes the library's dot-matrix layout of it.

namespace c1403::faceplate {

// A colour with its opacity, as the generator paints it.
struct Rgba {
    std::uint8_t r, g, b, a;
};

struct GradientStop {
    double offset;
    Rgba colour;
};

// The dot matrix: `cells` cells of cellColumns x cellRows dots; the top-left
// corner of the dot of cell c, column x, row y lies at
// (x0 + (c * cellStride + x) * pitchX, y0 + y * pitchY), dotW x dotH large.
struct DotGrid {
    double x0, y0;
    double pitchX, pitchY;
    double dotW, dotH;
    int cells, cellColumns, cellRows, cellStride;
};

// An indicator: its box and the caption printed in it (empty: a bar).
struct Indicator {
    const char* name;
    const char* caption;
    double x, y, w, h;
};

// The captions' font: its size in art units and its CSS weight; `stretched`:
// each caption drawn across its box's width.
struct IndicatorFont {
    double size;
    int weight;
    bool stretched;
};

// The lit LCD: dots and indicators in `ink`, the background a gradient left
// to right; an inverted indicator is an `ink` box with its letter in
// invertedText.
struct LcdPalette {
    Rgba dotOn, indicatorOn, invertedText;
    const GradientStop* background;
    std::size_t backgroundCount;
    const char* const* inverted;
    std::size_t invertedCount;
};

struct Lcd {
    DotGrid dots;
    // `(` and `)` are two boxes lit by one indicator, each under its name.
    const Indicator* indicators;
    std::size_t indicatorCount;
    IndicatorFont font;
    LcdPalette palette;
};

const calcu::shell::FaceplateLayout& pc1403Layout();
const Lcd& pc1403Lcd();

} // namespace c1403::faceplate
