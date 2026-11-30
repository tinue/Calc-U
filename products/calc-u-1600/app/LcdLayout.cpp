#include "app/LcdLayout.hpp"

#include <string>

namespace cu1600::lcd {

namespace {

using calcu::shell::DotMatrixIndicator;
using calcu::shell::DotMatrixLayout;
using K = DotMatrixIndicator::Kind;
using S = DotMatrixIndicator::Style;
using A = DotMatrixIndicator::Align;

// ── PC-1500/1500A layout constants -- hand-tuned to match the real
// device's indicator-bar/dot-matrix proportions; fractions of the panel's
// height and of its width less 4 pixels each side ─────────────────────────
constexpr double kP15PadX = 4;
constexpr double kP15IndicatorBarFraction = 18.0 / 42.0;
constexpr double kP15IndicatorFontHeightFraction = 0.277;
constexpr double kP15IndicatorTopInsetFraction = 0.01;
constexpr double kP15ContentScale = 24.52 / 31.1;
constexpr double kP15MatrixTopGapFraction = 0.2;

constexpr double kP15BusyX = 0.0053;
constexpr double kP15ShiftX = 0.0998;
constexpr double kP15JapX = 0.1943;
constexpr double kP15SmallX = 0.2572;
constexpr double kP15AngleX = 0.3579;
constexpr double kP15RunX = 0.5090;
constexpr double kP15ProX = 0.6034;
constexpr double kP15ReserveX = 0.6664;
constexpr double kP15DefX = 0.7922;
constexpr double kP15RomanIX = 0.8740;
constexpr double kP15RomanIIX = 0.8930;
constexpr double kP15RomanIIIX = 0.9245;
constexpr double kP15BatteryX = 0.9874;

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
    l.padX = kP15PadX;
    l.background = std::string(kPC1500Background);
    l.ink = std::string(kInk);
    l.fontSize = kP15ContentScale * kP15IndicatorFontHeightFraction;
    l.fontWeight = 600;
    // The bar takes its share of the content's height, the matrix the
    // rest, a gap below the bar.
    const double bar = kP15ContentScale * kP15IndicatorBarFraction / (1 + kP15IndicatorBarFraction);
    l.dots.x = 0;
    l.dots.w = 1;
    l.dots.y = bar + kP15ContentScale * kP15MatrixTopGapFraction;
    l.dots.h = kP15ContentScale - bar;
    const double top = kP15ContentScale * kP15IndicatorTopInsetFraction;
    const auto flag = [&](const char* name, double x, const char* caption) {
        return at(K::Flag, {name}, caption, x, top, 1, l.fontSize * 1.4);
    };
    DotMatrixIndicator angle = at(K::Join, {"DE", "G", "RAD"}, "", kP15AngleX, top, 1, l.fontSize * 1.4);
    const double dot = l.fontSize * 0.4;
    DotMatrixIndicator battery = at(K::Always, {}, "", kP15BatteryX, top, dot, dot);
    battery.style = S::Dot;
    l.indicators = {flag("BUSY", kP15BusyX, "BUSY"),
                    flag("SHIFT", kP15ShiftX, "SHIFT"),
                    flag("KANA", kP15JapX, "JPN"),
                    flag("SMALL", kP15SmallX, "SMALL"),
                    flag("RUN", kP15RunX, "RUN"),
                    flag("PRO", kP15ProX, "PRO"),
                    flag("RESERVE", kP15ReserveX, "RESERVE"),
                    flag("DEF", kP15DefX, "DEF"),
                    flag("I", kP15RomanIX, "I"),
                    flag("II", kP15RomanIIX, "II"),
                    flag("III", kP15RomanIIIX, "III"),
                    angle,
                    battery};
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
