#pragma once
#include <cstddef>
#include <cstdint>

#include "shell/FaceplateLayout.hpp"

// The faceplates as data, one table per layout group: the PC-1403H and the
// PC-1403 (faceplate/pc1403h.png and pc1403.png), the PC-1401 and the
// PC-1402 (pc1401.png and pc1402.png); a group's faceplates differ only in
// their print. The PC-1360 (pc1360.png) has its own, both SHIFT wells under
// `shift`, its LCD one cell of 150 x 32 dots. In the art's own units
// (2576 x 1150, the PC-1360's 2592 x 1048): the image size, the LCD
// rectangle, the key wells by the core's key ids (Sc61860Keyboard) and the
// POWER switch (the machine's control `power`, drawn ON; the group's
// overlay, faceplate/pc1403h-power-off.png, pc1401-power-off.png or
// pc1360-power-off.png, at OFF)
// as the library's faceplate layout; the LCD as the generator draws it: the dot
// grid, the indicators by the core's indicator names (Sc61860Lcd) with their
// captions and font, and the lit-LCD palette.
// Faceplate1403Layout.cpp is written by faceplate/keys.py from the
// generators; the CTest CalcU1600Sc61860FaceplateKeys keeps the two equal.
// app/LcdLayout1403 makes the library's dot-matrix layout of it.

namespace c1403::faceplate {

// A colour with its opacity, as the generator paints it.
struct Rgba {
    std::uint8_t r, g, b, a;
};

// The dot matrix: `cells` cells of cellColumns x cellRows dots; the top-left
// corner of the dot of cell c, column x, row y lies at
// (x0 + (c * cellStride + x) * pitchX, y0 + y * pitchY), dotW x dotH large.
struct DotGrid {
    double x0, y0;
    double pitchX, pitchY;
    double dotW, dotH;
    int cells, cellColumns, cellRows;
    double cellStride;
};

// An indicator: its box and the caption printed in it (empty: a bar).
struct Indicator {
    const char* name;
    const char* caption;
    double x, y, w, h;
};

// The lit LCD: dots in `dotOn`.
struct LcdPalette {
    Rgba dotOn;
};

// The indicators lit, as the art draws them: a picture of the LCD rectangle
// with every indicator lit on a clear ground (its file name next to the
// faceplates), `scale` pixels to an art unit.
struct SegmentsArt {
    const char* file;
    double scale;
};

struct Lcd {
    DotGrid dots;
    // `(` and `)` are two boxes lit by one indicator, each under its name.
    const Indicator* indicators;
    std::size_t indicatorCount;
    SegmentsArt art;
    LcdPalette palette;
};

// The PC-1403H's and the PC-1403's.
const calcu::shell::FaceplateLayout& pc1403Layout();
const Lcd& pc1403Lcd();
// The PC-1401's and the PC-1402's.
const calcu::shell::FaceplateLayout& pc1401Layout();
const Lcd& pc1401Lcd();
// The PC-1360's.
const calcu::shell::FaceplateLayout& pc1360Layout();
const Lcd& pc1360Lcd();

} // namespace c1403::faceplate
