#include "LedGeometry.hpp"

namespace cu59 {

namespace {

constexpr double kDigitHeight = 0.8;   ///< of the cell, in both styles

// ── Classic ─────────────────────────────────────────────────────────────────
// Measured on macro photos of a TI-59's LED chips without the red window. The
// unit is the distance from the centre of the top corner bars to the centre of
// the bottom ones; the origin is the top left corner bar, before the slant.
// The thin splits the photos show in segments A and D are bond wires in front
// of them, at another place in every digit.

struct Span { double from, to; };

constexpr double kWidth = 0.477;   ///< between the centres of the uprights
constexpr double kSlant = 0.115;   ///< the lenses show 0.08 to 0.15
/// 0.050 on the chip; drawn wider and with a slight glow, because a screen
/// cannot be as bright as the LEDs.
constexpr double kLine = 0.080;
constexpr double kGlowReach = 0.023;   ///< of the glow past a bar, before its blur
constexpr double kGlowBlur = 0.020;
/// The upper half of an upright (the lower one is its mirror image): a square
/// flush with the horizontal segment, four long bars, a square.
constexpr Span kUpright[] = {{-kLine / 2, 0.025}, {0.037, 0.128}, {0.140, 0.231}, {0.243, 0.334}, {0.346, 0.437}, {0.447, 0.487}};
/// A horizontal segment: a short, three long and a short bar.
constexpr Span kLevel[] = {{0.057, 0.095}, {0.103, 0.188}, {0.196, 0.281}, {0.289, 0.374}, {0.382, 0.420}};
constexpr Span kPointX{0.6825, 0.7575}, kPointY{0.898, 1.028};

class ChipDigit {
public:
    ChipDigit(double w, double h) : m_w(w), m_h(h), m_unit(h * kDigitHeight / (1 + kLine)) {}

    LedPart level(double y) const {
        LedPart p;
        for (const Span& s : kLevel) bar(p, s, {y - kLine / 2, y + kLine / 2});
        return p;
    }
    LedPart upright(double x, bool lower) const {
        LedPart p;
        for (const Span& s : kUpright) bar(p, {x - kLine / 2, x + kLine / 2}, lower ? Span{1 - s.to, 1 - s.from} : s);
        return p;
    }
    LedPart point() const {
        LedPart p;
        bar(p, kPointX, kPointY);
        return p;
    }
    double unit() const { return m_unit; }

private:
    void bar(LedPart& p, Span x, Span y) const {
        p.shapes.push_back(quad(x, y));
        p.glow.push_back(quad({x.from - kGlowReach, x.to + kGlowReach}, {y.from - kGlowReach, y.to + kGlowReach}));
    }
    LedShape quad(Span x, Span y) const { return {at(x.from, y.from), at(x.to, y.from), at(x.to, y.to), at(x.from, y.to)}; }
    // Slanted about its middle, the digit stays centred in the cell.
    LedPoint at(double x, double y) const {
        return {m_w / 2 + m_unit * (x - kWidth / 2 + kSlant * (0.5 - y)), m_h / 2 + m_unit * (y - 0.5)};
    }
    double m_w, m_h, m_unit;
};

LedGeometry classic(double w, double h) {
    const ChipDigit d(w, h);
    return {.segments = {d.level(0), d.upright(kWidth, false), d.upright(kWidth, true), d.level(1), d.upright(0, true),
                         d.upright(0, false), d.level(0.5)},
            .decimalPoint = d.point(),
            .active = {1.0, 0.212, 0.204},
            .glow = {1.0, 0.1, 0.1},
            .glowBlur = kGlowBlur * d.unit(),
            .glowOpacity = 0.6};
}

// ── Modernized ──────────────────────────────────────────────────────────────

LedGeometry modernized(double w, double h) {
    constexpr double slant = 0.14;
    const double minX = w * 0.22, minY = h * (1 - kDigitHeight) / 2;
    const double rw = w - 2 * minX, rh = h * kDigitHeight;
    const double sw = rw * 0.14, gap = sw * 0.15, c = sw * 0.5;
    const double hh = rh / 2, maxX = minX + rw, maxY = minY + rh, midY = minY + hh;
    const double hLen = rw - sw - 2 * gap, vLen = hh - sw - 2 * gap;
    auto part = [&](LedShape s) {
        for (LedPoint& p : s) p.x += slant * (h - p.y);   // the bottom of the cell stays put
        return LedPart{{s}, {s}};
    };
    auto hSeg = [&](double x, double y) {
        return part({{x + c, y}, {x + hLen - c, y}, {x + hLen, y + c}, {x + hLen - c, y + sw}, {x + c, y + sw}, {x, y + c}});
    };
    auto vSeg = [&](double x, double y) {
        return part({{x + c, y}, {x + sw, y + c}, {x + sw, y + vLen - c}, {x + c, y + vLen}, {x, y + vLen - c}, {x, y + c}});
    };
    LedPart point = ChipDigit(w, h).point();
    point.glow = point.shapes;
    return {.segments = {hSeg(minX + c + gap, minY),          // A top
                         vSeg(maxX - sw, minY + c + gap),     // B upper-right
                         vSeg(maxX - sw, midY + c + gap),     // C lower-right
                         hSeg(minX + c + gap, maxY - sw),     // D bottom
                         vSeg(minX, midY + c + gap),          // E lower-left
                         vSeg(minX, minY + c + gap),          // F upper-left
                         hSeg(minX + c + gap, midY - c)},     // G middle
            .decimalPoint = point,
            .active = {1.0, 0.1, 0.1},
            .glow = {1.0, 0.1, 0.1},
            .inactive = {0.2, 0.0, 0.0},
            .inactiveAlpha = 0.2,
            .glowBlur = 0.8 * sw,
            .glowOpacity = 0.6,
            .bloomBlur = 0.2 * sw};
}

} // namespace

LedGeometry ledGeometry(LedStyle style, double w, double h) {
    return style == LedStyle::Classic ? classic(w, h) : modernized(w, h);
}

} // namespace cu59
