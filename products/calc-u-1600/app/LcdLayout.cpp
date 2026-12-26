#include "app/LcdLayout.hpp"

#include <span>
#include <string>

namespace cu1600::lcd {

namespace {

using calcu::shell::DotMatrixIndicator;
using calcu::shell::DotMatrixLayout;

// An indicator's ink: from .. to in dot columns.
struct Item { const char* name; const char* caption; double from, to; };

// A panel in units of the faceplate's art: the dots in it and the
// indicators, as measured on photos of the real display with every one lit.
// The generators (faceplate/build_svg_1500.py, build_svg_1600.py) draw by
// the same numbers.
struct Panel {
    std::string_view background;
    const char* art;                 // the segments' art
    double width, height;
    double dotsX, dotsY;             // the matrix's top left corner
    int columns, rows;
    double pitchX, pitchY, dotW, dotH;
    double inkTop, inkBottom;        // of the indicators
    std::span<const Item> items;
};

constexpr double kArtScale = 3;    // pixels to a unit
constexpr double kInkMargin = 1;   // round letters reach a little beyond

constexpr Item kP15Items[] = {
    {"BUSY", "BUSY", 0.84, 8.74},          {"SHIFT", "SHIFT", 15.12, 23.78}, {"KANA", "カナ", 27.80, 31.49},
    {"SMALL", "SMALL", 35.37, 45.65},      {"DE", "DE", 54.73, 58.35},       {"G", "G", 58.83, 60.59},
    {"RAD", "RAD", 61.07, 67.09},          {"RUN", "RUN", 78.68, 84.59},     {"PRO", "PRO", 90.72, 96.74},
    {"RESERVE", "RESERVE", 102.95, 116.80}, {"DEF", "DEF", 123.83, 129.33},  {"I", "I", 136.34, 137.48},
    {"II", "II", 138.05, 139.79},          {"III", "III", 140.34, 142.64},
};
constexpr Panel kP15{kPC1500Background, "pc1500-segments.webp", 2309, 208, 68, 91.5, 156, 7,
                     13.85, 15.45, 11.9, 13.1, 27.0, 57.2, kP15Items};
constexpr double kP15BatteryColumn = 155.1;   // the battery dot's centre
constexpr double kP15BatterySize = 20.6;

constexpr Item kP16Items[] = {
    {"BUSY", "BUSY", -1.30, 7.80},     {"SHIFT", "SHIFT", 9.00, 19.05},       {"S", "S", 22.10, 24.00},
    {"ROMAJI", "ローマ字", 25.10, 34.75}, {"KANA", "→カナ", 35.05, 42.00},       {"SMALL", "SMALL", 46.75, 58.40},
    {"DE", "DE", 62.70, 66.75},        {"G", "G", 67.40, 69.35},              {"RAD", "RAD", 70.00, 76.90},
    {"RUN", "RUN", 82.65, 89.35},      {"PRO", "PRO", 89.90, 96.75},          {"RESERVE", "RESERVE", 102.00, 118.10},
    {"DEF", "DEF", 122.35, 128.65},    {"I", "I", 129.80, 131.25},            {"II", "II", 131.90, 133.90},
    {"III", "III", 134.55, 137.20},    {"CTRL", "CTRL", 139.85, 148.95},      {"BATT", "BATT", 150.05, 157.25},
};
constexpr Panel kP16{kPC1600Background, "pc1600-segments.webp", 2060, 487, 98, 105, 156, 32,
                     11.83, 11.83, 10.2, 10.2, 32.2, 61.8, kP16Items};

DotMatrixLayout layout(const Panel& p) {
    DotMatrixLayout l;
    l.background = std::string(p.background);
    l.ink = std::string(kInk);
    l.width = p.width;
    l.height = p.height;
    l.art = p.art;
    l.artScale = kArtScale;
    l.dots.x = p.dotsX;
    l.dots.y = p.dotsY;
    l.dots.w = p.columns * p.pitchX;
    l.dots.h = p.rows * p.pitchY;
    l.dots.pitchX = p.pitchX;
    l.dots.pitchY = p.pitchY;
    l.dots.dotW = p.dotW;
    l.dots.dotH = p.dotH;
    for (const Item& i : p.items) {
        DotMatrixIndicator s;
        s.kind = DotMatrixIndicator::Kind::Flag;
        s.style = DotMatrixIndicator::Style::Art;
        s.names = {i.name};
        s.caption = i.caption;
        s.x = p.dotsX + i.from * p.pitchX - kInkMargin;
        s.y = p.inkTop - kInkMargin;
        s.w = (i.to - i.from) * p.pitchX + 2 * kInkMargin;
        s.h = p.inkBottom - p.inkTop + 2 * kInkMargin;
        l.indicators.push_back(std::move(s));
    }
    return l;
}

DotMatrixLayout pc1500() {
    DotMatrixLayout l = layout(kP15);
    DotMatrixIndicator battery;
    battery.kind = DotMatrixIndicator::Kind::Always;
    battery.style = DotMatrixIndicator::Style::Art;   // fainter in the art than the others, as on the glass
    battery.w = battery.h = kP15BatterySize + 2 * kInkMargin;
    battery.x = kP15.dotsX + kP15BatteryColumn * kP15.pitchX - battery.w / 2;
    battery.y = (kP15.inkTop + kP15.inkBottom - battery.h) / 2;
    l.indicators.push_back(std::move(battery));
    return l;
}

} // namespace

const calcu::shell::DotMatrixLayout& layoutFor(const calcu::machine::ModelId& model) {
    static const DotMatrixLayout p15 = pc1500();
    static const DotMatrixLayout p16 = layout(kP16);
    return model.value == "PC-1600" ? p16 : p15;
}

} // namespace cu1600::lcd
