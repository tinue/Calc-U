#pragma once
#include <cstddef>
#include <cstdint>

#include "shell/FaceplateLayout.hpp"

// The PC-1403H faceplate (faceplate/pc1403h.png) as data, in the art's own
// units (2576 x 1150): the image size, the LCD rectangle and the key wells
// by the core's key ids (Keyboard1403) as the library's faceplate layout;
// the LCD as the generator draws it: the dot grid, the status segments by
// the core's indicator names (Lcd1403) with their captions and font, the
// power switch (art only, not a key) and the lit-LCD palette.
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

// A status segment: its box and the caption printed in it (empty: a bar).
struct Segment {
    const char* name;
    const char* caption;
    double x, y, w, h;
};

// The captions' font: its size in art units and its CSS weight; `stretched`:
// each caption drawn across its box's width.
struct SegmentFont {
    double size;
    int weight;
    bool stretched;
};

// The lit LCD: dots and segments in `ink`, an off dot as a faint ghost, the
// background a gradient left to right; an inverted segment is an `ink` box
// with its letter in invertedText.
struct LcdPalette {
    Rgba dotOn, dotOff, segmentOn, invertedText;
    const GradientStop* background;
    std::size_t backgroundCount;
    const char* const* inverted;
    std::size_t invertedCount;
};

struct Lcd {
    DotGrid dots;
    // `(` and `)` are two boxes lit by one indicator, each under its name.
    const Segment* segments;
    std::size_t segmentCount;
    SegmentFont font;
    LcdPalette palette;
};

const calcu::shell::FaceplateLayout& pc1403hLayout();
const Lcd& pc1403hLcd();
const calcu::shell::KeyRect& pc1403hPowerSwitch();

} // namespace c1403::faceplate
