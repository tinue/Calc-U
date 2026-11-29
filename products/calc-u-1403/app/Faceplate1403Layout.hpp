#pragma once
#include <cstddef>
#include <cstdint>

// The PC-1403H faceplate (faceplate/pc1403h.png) as data, in the art's own
// units (2576 x 1150): the key wells by the core's key ids (Keyboard1403),
// the LCD's dot grid, the status segments by the core's indicator names
// (Lcd1403), the power switch (art only, not a key) and the lit-LCD palette.
// Faceplate1403Layout.cpp is written by faceplate/keys.py from the
// generator; the CTest CalcU1403FaceplateKeys keeps the two equal.

namespace c1403::faceplate {

// A named rectangle in art units.
struct Rect {
    const char* name;
    double x, y, w, h;
};

// A colour with its opacity, as the generator paints it.
struct Rgba {
    std::uint8_t r, g, b, a;
};

struct GradientStop {
    double offset;
    Rgba colour;
};

// The dot matrix: `cells` cells of cellColumns x cellRows dots; the top-left
// dot of cell c, column x, row y lies at
// (x0 + (c * cellStride + x) * pitchX, y0 + y * pitchY), dotW x dotH large.
struct DotGrid {
    double x0, y0;
    double pitchX, pitchY;
    double dotW, dotH;
    int cells, cellColumns, cellRows, cellStride;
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

struct Layout {
    double imageWidth, imageHeight;
    Rect lcdRect;
    const Rect* keys;
    std::size_t keyCount;
    DotGrid dots;
    // `(` and `)` are two boxes lit by one indicator, each under its name.
    const Rect* segments;
    std::size_t segmentCount;
    Rect powerSwitch;
    LcdPalette palette;
};

const Layout& pc1403hLayout();

} // namespace c1403::faceplate
