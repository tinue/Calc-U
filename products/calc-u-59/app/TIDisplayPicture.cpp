#include "TIDisplayPicture.hpp"
#include "LedGeometry.hpp"
#include "SevenSegment.hpp"
#include "formats/Png.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <variant>

namespace cu59 {

namespace {

constexpr int kCellW = 34, kCellH = 40, kCells = 12, kMargin = 8;   // a cell as on the faceplate

using Rgb8 = std::array<std::uint8_t, 3>;

Rgb8 bytesOf(const LedColour& c) {
    auto byte = [](double v) { return static_cast<std::uint8_t>(std::lround(v * 255)); };
    return {byte(c.r), byte(c.g), byte(c.b)};
}

struct Canvas {
    int w, h;
    std::vector<std::uint8_t> rgb;
    Canvas(int width, int height) : w(width), h(height), rgb(static_cast<std::size_t>(width * height * 3)) {
        const Rgb8 background = bytesOf(kLedBackground);
        for (std::size_t i = 0; i < rgb.size(); ++i) rgb[i] = background[i % 3];
    }
    // A filled convex polygon at (ox, oy), each pixel covered by the share of its 8 × 8 points inside.
    void polygon(const LedShape& s, double ox, double oy, const Rgb8& colour) {
        constexpr int kSub = 8;
        double x0 = w, y0 = h, x1 = 0, y1 = 0;
        for (const LedPoint& p : s) {
            x0 = std::min(x0, ox + p.x), x1 = std::max(x1, ox + p.x);
            y0 = std::min(y0, oy + p.y), y1 = std::max(y1, oy + p.y);
        }
        auto inside = [&](double x, double y) {
            for (std::size_t i = 0; i < s.size(); ++i) {
                const LedPoint &a = s[i], &b = s[(i + 1) % s.size()];
                if ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x) < 0) return false;
            }
            return true;
        };
        for (int y = std::max(0, static_cast<int>(std::floor(y0))); y < std::min<double>(h, y1); ++y)
            for (int x = std::max(0, static_cast<int>(std::floor(x0))); x < std::min<double>(w, x1); ++x) {
                int n = 0;
                for (int k = 0; k < kSub * kSub; ++k)
                    n += inside(x + (k % kSub + 0.5) / kSub - ox, y + (k / kSub + 0.5) / kSub - oy);
                std::uint8_t* p = &rgb[static_cast<std::size_t>((y * w + x) * 3)];
                for (std::size_t c = 0; c < 3; ++c)
                    p[c] = static_cast<std::uint8_t>((p[c] * (kSub * kSub - n) + colour[c] * n + kSub * kSub / 2) / (kSub * kSub));
            }
    }
};

} // namespace

std::vector<std::uint8_t> displayPicture(const calcu::machine::DisplayOutput& o) {
    Canvas c(kCells * kCellW + 2 * kMargin, kCellH + 2 * kMargin);
    const LedGeometry g = ledGeometry(LedStyle::Classic, kCellW, kCellH);
    const Rgb8 active = bytesOf(g.active);
    const auto* frame = std::get_if<calcu::machine::SegmentFrame>(&o.frame);
    double calc = 0;
    for (const auto& i : o.indicators)
        if (i.on) calc = std::max(calc, static_cast<double>(i.brightness.value_or(1.0f)));
    for (int i = 0; i < kCells; ++i) {
        std::uint8_t glyph = 0, level = 0;
        bool point = false;
        if (frame && static_cast<std::size_t>(i) < frame->positions.size()) {
            const auto& p = frame->positions[static_cast<std::size_t>(i)];
            for (std::size_t s = 0; s < 7 && s < p.lit.size(); ++s)
                if (p.lit[s]) glyph = static_cast<std::uint8_t>(glyph | (1u << s));
            level = static_cast<std::uint8_t>(std::lround(std::clamp(static_cast<double>(p.brightness.value_or(1.0f)), 0.0, 1.0) * 255));
            point = p.lit.size() > 7 && p.lit[7] && level > 0;
        }
        const LedCell cell = ledCell(i, glyph, level, calc);
        const double ox = kMargin + (kCells - 1 - i) * kCellW, oy = kMargin;
        auto light = [&](const LedPart& part) {
            for (const LedShape& s : part.shapes) c.polygon(s, ox, oy, active);
        };
        if (cell.opacity > 0)
            for (std::size_t s = 0; s < 7; ++s)
                if ((cell.segments >> s) & 1u) light(g.segments[s]);
        if (point) light(g.decimalPoint);
    }
    calcu::formats::PngWriter png(c.w, c.h, 0);
    png.addRows(c.rgb.data(), c.h);
    return png.finish();
}

} // namespace cu59
