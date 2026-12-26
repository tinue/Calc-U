#include "app/LcdLayout.hpp"

#include <string>

namespace cu1600::lcd {

namespace {

using calcu::shell::DotMatrixIndicator;
using calcu::shell::DotMatrixLayout;
using K = DotMatrixIndicator::Kind;
using S = DotMatrixIndicator::Style;
using A = DotMatrixIndicator::Align;

// ── PC-1500/1500A layout constants -- the panel in units of the
// faceplate's art, the dots in it as measured on photos of a PC-1500A
// (faceplate/build_svg_1500.py draws by the same numbers). The segments'
// art has kP15ArtScale pixels to a unit. ─────────────────────────────────
constexpr double kP15Width = 2309;
constexpr double kP15Height = 208;
constexpr double kP15ArtScale = 3;
constexpr double kP15DotsX = 68;
constexpr double kP15DotsY = 91.5;
constexpr double kP15Column = 13.85;
constexpr double kP15Row = 15.45;
constexpr double kP15DotW = 11.9;
constexpr double kP15DotH = 13.1;

// The indicators' ink, measured on a photo of a PC-1500A with every one lit:
// from .. to in dot columns, the letters' top and bottom in units.
struct P15Item { const char* name; const char* caption; double from, to; };
constexpr P15Item kP15Items[] = {
    {"BUSY", "BUSY", 0.84, 8.74},          {"SHIFT", "SHIFT", 15.12, 23.78}, {"KANA", "カナ", 27.80, 31.49},
    {"SMALL", "SMALL", 35.37, 45.65},      {"DE", "DE", 54.73, 58.35},       {"G", "G", 58.83, 60.59},
    {"RAD", "RAD", 61.07, 67.09},          {"RUN", "RUN", 78.68, 84.59},     {"PRO", "PRO", 90.72, 96.74},
    {"RESERVE", "RESERVE", 102.95, 116.80}, {"DEF", "DEF", 123.83, 129.33},  {"I", "I", 136.34, 137.48},
    {"II", "II", 138.05, 139.79},          {"III", "III", 140.34, 142.64},
};
constexpr double kP15InkTop = 27.0;
constexpr double kP15InkBottom = 57.2;
constexpr double kP15InkMargin = 1;   // round letters reach a little beyond

constexpr double kP15BatteryColumn = 155.1;   // the battery dot's centre
constexpr double kP15BatterySize = 20.6;

// ── PC-1600 layout constants -- hand-tuned; fractions are of the panel's
// own width/height directly. ──────────────────────────────────────────────
constexpr double kP16IndicatorRowTop = 0.03;
constexpr double kP16LabelFontHeightFraction = 26.0 / 337.0; // labelFontSize / canvasSize.height
constexpr double kP16RowHeightFraction = kP16LabelFontHeightFraction * 1.15;
constexpr double kP16MatrixLeft = 0.05;
constexpr double kP16MatrixRight = 0.955;
constexpr double kP16MatrixTop = 0.18;
constexpr double kP16MatrixBottom = 1.00;
constexpr double kP16RowLeft = 0.025;
constexpr double kP16RowRight = 0.9205;

struct P16Item { const char* name; double rawX; };
// rawStartX, measured on a close-up of the PC-1600 display -- fixed reference
// data, remapped below into [kP16RowLeft, kP16RowRight].
constexpr P16Item kP16Items[] = {
    {"busy", 0.04837}, {"shift", 0.10587}, {"s", 0.17526}, {"romaji", 0.19389}, {"kana", 0.2502},
    {"small", 0.31047}, {"degrad", 0.39611}, {"run", 0.50436}, {"pro", 0.54401},
    {"reserve", 0.60984}, {"def", 0.72086}, {"roman", 0.76209}, {"ctrl", 0.81562},
    {"batt", 0.87192},
};
constexpr double kP16MeasuredLeft = 0.04837;  // kP16Items[0] (busy)
constexpr double kP16MeasuredRight = 0.87192; // kP16Items[last] (batt)

double p16StartX(double rawX) {
    const double t = (rawX - kP16MeasuredLeft) / (kP16MeasuredRight - kP16MeasuredLeft);
    return kP16RowLeft + t * (kP16RowRight - kP16RowLeft);
}

DotMatrixIndicator at(K kind, std::vector<std::string> names, std::string caption, double x, double y, double w,
                      double h) {
    DotMatrixIndicator i;
    i.kind = kind;
    i.names = std::move(names);
    i.caption = std::move(caption);
    i.x = x;
    i.y = y;
    i.w = w;
    i.h = h;
    return i;
}

double p16X(std::string_view item) {
    for (const auto& i : kP16Items)
        if (item == i.name) return p16StartX(i.rawX);
    return 0.0;
}

DotMatrixLayout pc1500() {
    DotMatrixLayout l;
    l.background = std::string(kPC1500Background);
    l.ink = std::string(kInk);
    l.width = kP15Width;
    l.height = kP15Height;
    l.art = "pc1500-segments.webp";
    l.artScale = kP15ArtScale;
    l.dots.x = kP15DotsX;
    l.dots.y = kP15DotsY;
    l.dots.w = 156 * kP15Column;
    l.dots.h = 7 * kP15Row;
    l.dots.pitchX = kP15Column;
    l.dots.pitchY = kP15Row;
    l.dots.dotW = kP15DotW;
    l.dots.dotH = kP15DotH;
    for (const P15Item& i : kP15Items) {
        DotMatrixIndicator s = at(K::Flag, {i.name}, i.caption, kP15DotsX + i.from * kP15Column - kP15InkMargin,
                                  kP15InkTop - kP15InkMargin, (i.to - i.from) * kP15Column + 2 * kP15InkMargin,
                                  kP15InkBottom - kP15InkTop + 2 * kP15InkMargin);
        s.style = S::Art;
        l.indicators.push_back(std::move(s));
    }
    const double size = kP15BatterySize + 2 * kP15InkMargin;
    DotMatrixIndicator battery = at(K::Always, {}, "", kP15DotsX + kP15BatteryColumn * kP15Column - size / 2,
                                    (kP15InkTop + kP15InkBottom - size) / 2, size, size);
    battery.style = S::Art;   // fainter in the art than the others, as on the glass
    l.indicators.push_back(std::move(battery));
    return l;
}

DotMatrixLayout pc1600() {
    DotMatrixLayout l;
    l.background = std::string(kPC1600Background);
    l.ink = std::string(kInk);
    l.fontSize = kP16LabelFontHeightFraction;
    l.fontWeight = 500;
    l.dots.x = kP16MatrixLeft;
    l.dots.w = kP16MatrixRight - kP16MatrixLeft;
    l.dots.y = kP16MatrixTop;
    l.dots.h = kP16MatrixBottom - kP16MatrixTop;
    // Each caption starts at its position and runs to the panel's right
    // edge, centred in the row.
    const auto slot = [](K kind, std::vector<std::string> names, const char* caption, double x, double scale = 1.0,
                         S style = S::Text) {
        DotMatrixIndicator i = at(kind, std::move(names), caption, x, kP16IndicatorRowTop, 1 - x, kP16RowHeightFraction);
        i.align = A::Middle;
        i.scale = scale;
        i.style = style;
        return i;
    };
    const auto flag = [&](const char* name, const char* item, const char* caption, double scale = 1.0,
                          S style = S::Text) { return slot(K::Flag, {name}, caption, p16X(item), scale, style); };
    l.indicators = {flag("BUSY", "busy", "BUSY"),
                    flag("SHIFT", "shift", "SHIFT"),
                    flag("S", "s", "S", 1.0, S::Inverted),
                    // The romaji->kana caption shares the window after S and is
                    // printed small on the glass. The "kana" position is an estimate
                    // (the other positions are measured) that keeps both parts clear
                    // of SMALL.
                    flag("ROMAJI", "romaji", "ローマ字", 0.75),
                    flag("KANA", "kana", "→カナ", 0.75),
                    flag("SMALL", "small", "SMALL"),
                    flag("RUN", "run", "RUN"),
                    flag("PRO", "pro", "PRO"),
                    flag("RESERVE", "reserve", "RESERVE"),
                    flag("DEF", "def", "DEF"),
                    flag("CTRL", "ctrl", "CTRL"),
                    flag("BATT", "batt", "BATT", 1.0, S::Inverted),
                    slot(K::Join, {"DE", "G", "RAD"}, "", p16X("degrad")),
                    slot(K::First, {"I", "II", "III"}, "", p16X("roman"))};
    return l;
}

} // namespace

const calcu::shell::DotMatrixLayout& layoutFor(const calcu::machine::ModelId& model) {
    static const DotMatrixLayout p15 = pc1500();
    static const DotMatrixLayout p16 = pc1600();
    return model.value == "PC-1600" ? p16 : p15;
}

} // namespace cu1600::lcd
