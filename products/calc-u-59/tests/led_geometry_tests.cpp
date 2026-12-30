// app/LedGeometry: what every frontend relies on when it fills the shapes.

#include "TestHarness.hpp"
#include "../app/LedGeometry.hpp"
#include <algorithm>
#include <cmath>

namespace {

using namespace cu59;

constexpr double kW = 172, kH = 203.75;   // a cell on the faceplate

double area(const LedShape& s) {
    double a = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        const LedPoint &p = s[i], &q = s[(i + 1) % s.size()];
        a += (p.x * q.y - q.x * p.y) / 2;
    }
    return a;
}

} // namespace

TEST(led_shapes_turn_one_way_and_stay_in_the_cell) {
    for (LedStyle style : {LedStyle::Modernized, LedStyle::Classic}) {
        const LedGeometry g = ledGeometry(style, kW, kH);
        auto check = [&](const LedPart& part) {
            CHECK(!part.shapes.empty());
            CHECK_EQ(part.shapes.size(), part.glow.size());
            for (const auto* list : {&part.shapes, &part.glow})
                for (const LedShape& s : *list) {
                    CHECK(area(s) > 0);
                    for (const LedPoint& p : s) CHECK(p.x > 0 && p.x < kW && p.y > 0 && p.y < kH);
                }
        };
        for (const LedPart& s : g.segments) check(s);
        check(g.decimalPoint);
    }
}

TEST(led_decimal_point_is_the_same_in_both_styles_and_clear_of_the_digit) {
    const LedGeometry modern = ledGeometry(LedStyle::Modernized, kW, kH), classic = ledGeometry(LedStyle::Classic, kW, kH);
    const LedShape &a = modern.decimalPoint.shapes.at(0), &b = classic.decimalPoint.shapes.at(0);
    CHECK_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); ++i) CHECK(a[i].x == b[i].x && a[i].y == b[i].y);
    for (const LedGeometry* g : {&modern, &classic}) {
        const LedShape& point = g->decimalPoint.shapes[0];
        double left = kW, bottom = 0, digitRight = 0, digitBottom = 0;
        for (const LedPoint& p : point) left = std::min(left, p.x), bottom = std::max(bottom, p.y);
        for (int bit : {2, 3})   // C and D, the segments beside it
            for (const LedShape& s : g->segments[static_cast<std::size_t>(bit)].shapes)
                for (const LedPoint& p : s) {
                    digitBottom = std::max(digitBottom, p.y);
                    if (p.y > kH * 0.75) digitRight = std::max(digitRight, p.x);
                }
        CHECK(left > digitRight);
        CHECK(std::abs(bottom - digitBottom) < kH * 0.02);
    }
}
