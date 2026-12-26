#pragma once
#include <cstddef>
#include <cstdint>
#include <span>

#include "shell/FaceplateLayout.hpp"

// The faceplates as data, one table per layout group: a group's faceplates
// differ only in their print. In the art's own units: the image size, the LCD
// rectangle, the key wells by the core's key ids (Sc61860Keyboard) and the
// slide switch (the machine's control `power` or `slide`, with an overlay for
// each position but the one the art shows) as the library's faceplate layout;
// the LCD as the generator draws it: the dot grid (a glass that is one full
// dot matrix is one cell), the indicators by the core's indicator names
// (Sc61860Lcd) with their captions, and the lit-LCD palette.
// Faceplate1403Layout.cpp is written by faceplate/keys.py from
// faceplate/faceplates.json and the generators; the CTest
// CalcU1600Sc61860FaceplateKeys keeps them equal.
// app/LcdLayout1403 makes the library's dot-matrix layout of it.

namespace c1403::faceplate {

// A colour with its opacity, as the generator paints it.
struct Rgba {
    std::uint8_t r, g, b, a;
};

// The dot matrix: `lines` lines, `lineStride` pitches apart, of `cells` cells of cellColumns x cellRows dots; the top-left
// corner of the dot of cell c, column x, row y lies at
// (x0 + (c * cellStride + x) * pitchX, y0 + y * pitchY), dotW x dotH large.
struct DotGrid {
    double x0, y0;
    double pitchX, pitchY;
    double dotW, dotH;
    int cells, cellColumns, cellRows;
    double cellStride;
    int lines;
    double lineStride;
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

// One layout group's faceplate, and its LCD's colours by their names in the
// chrome.
struct Plate {
    const calcu::shell::FaceplateLayout& layout;
    const Lcd& lcd;
    const char* glassColour;   // clear: the art shows
    const char* inkColour;     // a lit dot
};

// A model's art (Qt's :/faceplates/, the Web's img/) and its index in plates().
struct ModelPlate {
    const char* model;
    const char* art;
    std::size_t plate;
};

std::span<const Plate> plates();
std::span<const ModelPlate> modelPlates();

} // namespace c1403::faceplate
