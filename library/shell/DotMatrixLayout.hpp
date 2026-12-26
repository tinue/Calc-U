#pragma once
#include "machine/Display.hpp"
#include "sessions/Value.hpp"
#include <string>
#include <vector>

// How a GUI draws a dot-matrix LCD (machine::DotMatrixFrame) and its status
// indicators: one value per model, the same for every GUI (Qt's
// DotMatrixLcd, the Web's paintDotMatrix). Positions are in the panel's
// units: the panel is `width` x `height` units after `padX` logical pixels
// are taken off at its left and right. Colours are names of the product's
// chrome (ChromeColours::more). A dot or an indicator with a brightness
// (the core's duty, through the session's sessions/Glass where the display
// has one) is drawn in its ink with the ink's alpha times that brightness,
// over the glass.

namespace calcu::shell {

// Where the dots lie. Dot (col, row) is centred in its pitch cell; the
// cells start at (x, y). A pitch of 0 is the area's width (height) over the
// frame's columns (rows); a dot size of 0 is `dotFill` of the smaller pitch,
// square. With `cellColumns`, the frame's columns come in character cells
// of that many dots, each `cellStride` pitches after the one before (the
// gap between characters is not in the frame; a glass may space its cells
// by a fraction of a pitch). `cellRows` and `cellStrideY` are the same for the
// rows of a glass with more than one line of characters.
struct DotGrid {
    double x = 0, y = 0, w = 0, h = 0;
    double pitchX = 0, pitchY = 0;
    double dotW = 0, dotH = 0;
    double dotFill = 0.9;
    int cellColumns = 0;
    double cellStride = 0;
    int cellRows = 0;
    double cellStrideY = 0;
};

// A status indicator. What it shows: Flag `caption` while names[0] is lit;
// Join the lit names joined (DE, G, RAD: "DEG", "GRAD"); First the first lit
// name; Always `caption` always. Where: its box (x, y, w, h); text starts at
// x, at the box's top (Top) or its middle (Middle), or centred in the box
// (Centre). How: Text in `colour`; Inverted the text in the background
// colour on a rounded box of `colour`; Dot a filled circle as high as the
// box at its top-left; Bar the box filled; Art the layout's art cut to the
// box (the segment as the faceplate's art draws it lit, whatever it shows).
// With `fitWidth` the text is drawn scaled across the box's width, centred
// in it (a caption printed to the width of its segment, as SVG's
// textLength), and an Inverted one's rounded box is the indicator's box.
struct DotMatrixIndicator {
    enum class Kind { Flag, Join, First, Always };
    enum class Style { Text, Inverted, Dot, Bar, Art };
    enum class Align { Top, Middle, Centre };
    Kind kind = Kind::Flag;
    std::vector<std::string> names;
    std::string caption;
    double x = 0, y = 0, w = 0, h = 0;
    Align align = Align::Top;
    double scale = 1.0;   // of the layout's font size
    Style style = Style::Text;
    std::string colour;   // empty: the layout's ink
    bool fitWidth = false;
    std::string textColour;   // Inverted: the text's colour name; empty: the layout's background
};

struct DotMatrixLayout {
    double width = 1, height = 1;   // the panel in units
    double padX = 0;                // logical pixels off the left and the right
    std::string background, ink;    // chrome colour names
    DotGrid dots;
    double fontSize = 0;            // units of height; drawn in whole pixels
    int fontWeight = 400;           // CSS weights (Qt's QFont::Weight is the same)
    // The Art indicators' picture: its file name next to the faceplate's art,
    // the panel's top-left at its top-left, `artScale` pixels to a unit; it
    // may end below the last indicator;
    // transparent but where a segment is lit, in its ink at its opacity.
    std::string art;
    double artScale = 0;
    std::vector<DotMatrixIndicator> indicators;   // in drawing order
};

// An indicator as drawn for one frame, at `brightness` (0 to 1): the
// output's brightness of the name it shows, the brightest of a Join's; 1
// for a name without one and for Always. A name is lit while it is on or
// has a brightness above 0 (lit for moments since the last reading).
struct LitIndicator {
    std::string text;
    const DotMatrixIndicator* slot = nullptr;
    float brightness = 1.0f;
};

// The indicators lit in `frame`, in drawing order.
std::vector<LitIndicator> litIndicators(const DotMatrixLayout&, const machine::DisplayOutput& frame);

// The Web's form: {width, height, padX, background, ink, dots: {x, y, w, h,
// pitchX, pitchY, dotW, dotH, dotFill, cellColumns, cellStride, cellRows, cellStrideY}, fontSize,
// fontWeight, indicators: [{kind: "flag" | "join" | "first" | "always",
// names, caption, x, y, w, h, align: "top" | "middle" | "centre", scale,
// style: "text" | "inverted" | "dot" | "bar" | "art", colour, fitWidth,
// textColour}], art, artScale}.
sessions::Value toValue(const DotMatrixLayout&);

} // namespace calcu::shell
