// app/KeyLayout's tables and app/LcdLayout on the library's FaceplateLayout
// and DotMatrixLayout (the plotter paper's cases are in
// tests/plotter_paper_tests.cpp).

#include <initializer_list>
#include <string>
#include <vector>

#include "app/KeyLayout/Faceplates.hpp"
#include "app/LcdLayout.hpp"
#include "app/SharpChrome.hpp"
#include "machine/Display.hpp"
#include "TestHarness.hpp"

namespace {

using calcu::machine::ModelId;
namespace shell = calcu::shell;

TEST(test_faceplate_fit) {
    CHECK(&KeyLayout::layoutFor(ModelId{"PC-1500"}) == &KeyLayout::layoutFor(ModelId{"PC-1500A"}));
    for (const char* model : {"PC-1500", "PC-1600"}) {
        const shell::FaceplateLayout& l = KeyLayout::layoutFor(ModelId{model});
        const int h = 400;
        const int w = static_cast<int>(2 * h * l.imageWidth / l.imageHeight);
        const shell::FittedLayout f = shell::fitLayout(l, w, h);
        CHECK(f.keys.size() == l.keyCount);
        CHECK(f.lcd.valid());
        // Every key's centre, as fitted, hits that key (or one listed earlier
        // that overlaps) in the hit map.
        const shell::HitMap m = shell::hitMap(l, 0);
        const double scale = static_cast<double>(f.art.w) / l.imageWidth;
        bool allHit = true;
        for (std::size_t i = 0; i < f.keys.size(); ++i) {
            const auto& r = f.keys[i];
            if (!r.valid()) continue;
            const auto key = shell::keyAt(m, scale, r.x - f.art.x + r.w / 2, r.y - f.art.y + r.h / 2);
            bool earlier = false;
            for (std::size_t j = 0; j <= i && key; ++j) earlier = earlier || m.keys[j].first == *key;
            if (!earlier) allHit = false;
        }
        CHECK(allHit);
        CHECK(shell::keyIndex(l, "enter") >= 0);
    }
}

// The PC-1600's two SHIFT keys are one machine key: the one pressed is drawn
// pressed, the top one when no press was on either (typing).
TEST(test_faceplate_held_key_of_press) {
    const shell::FaceplateLayout& l = KeyLayout::layoutFor(ModelId{"PC-1600"});
    std::vector<int> shifts;
    for (std::size_t i = 0; i < l.keyCount; ++i)
        if (std::string(l.keys[i].name) == "shift") shifts.push_back(static_cast<int>(i));
    CHECK(shifts.size() == 2);
    if (shifts.size() != 2) return;
    const shell::KeyRect& bottom = l.keys[shifts[1]];
    CHECK(bottom.y > l.keys[shifts[0]].y);
    CHECK_EQ(shell::heldKeyIndex(l, "shift", bottom.x + bottom.w / 2, bottom.y + bottom.h / 2), shifts[1]);
    CHECK_EQ(shell::heldKeyIndex(l, "shift", -1, -1), shifts[0]);
}

calcu::machine::DisplayOutput frameWith(std::initializer_list<const char*> lit) {
    calcu::machine::DisplayOutput frame;
    for (const char* name : {"BUSY", "SHIFT", "ROMAJI", "KANA", "S", "BATT", "DE", "G", "RAD", "I", "II", "III"}) {
        bool on = false;
        for (const char* l : lit) on = on || std::string(l) == name;
        frame.indicators.push_back({name, on, std::nullopt});
    }
    return frame;
}

TEST(test_lcd_indicators) {
    using Style = shell::DotMatrixIndicator::Style;
    const auto lit = [](const char* model, std::initializer_list<const char*> names) {
        return shell::litIndicators(cu1600::lcd::layoutFor(ModelId{model}), frameWith(names));
    };
    // PC-1500: each indicator is cut out of the art, KANA reads カナ, G stands
    // right after DE, the battery dot is always on.
    auto p15 = lit("PC-1500A", {"KANA", "DE", "G"});
    CHECK(p15.size() == 4);
    if (p15.size() != 4) return;
    CHECK(p15[0].text == "カナ" && p15[0].slot->style == Style::Art);
    CHECK(p15[1].text == "DE" && p15[2].text == "G");
    const double gap = p15[2].slot->x - (p15[1].slot->x + p15[1].slot->w);
    CHECK(gap > 0 && gap < 10);
    CHECK(p15[3].slot->kind == shell::DotMatrixIndicator::Kind::Always && p15[3].slot->style == Style::Art);
    // No two boxes overlap, and each is in the panel: a cut would show a part of its neighbour.
    for (const char* model : {"PC-1500", "PC-1600"}) {
        const auto& l = cu1600::lcd::layoutFor(ModelId{model});
        for (std::size_t i = 0; i < l.indicators.size(); ++i) {
            const auto& s = l.indicators[i];
            CHECK(s.x >= 0 && s.y >= 0 && s.x + s.w <= l.width && s.y + s.h <= l.dots.y);
            if (i > 0) CHECK(s.x >= l.indicators[i - 1].x + l.indicators[i - 1].w);
        }
        CHECK(l.dots.x + l.dots.w <= l.width && l.dots.y + l.dots.h <= l.height);
    }
    // PC-1500: I and II each have their own place.
    CHECK(lit("PC-1500", {"I", "II"}).size() == 3);
    // PC-1600: each at its own place too, I, II and III as well; no battery dot.
    auto p16 = lit("PC-1600", {"S", "ROMAJI", "KANA", "BATT", "II", "III"});
    CHECK(p16.size() == 6);
    if (p16.size() != 6) return;
    CHECK(p16[0].text == "S" && p16[1].text == "ローマ字" && p16[2].text == "→カナ");
    CHECK(p16[3].text == "II" && p16[4].text == "III" && p16[5].text == "BATT");
    for (const auto& i : p16) CHECK(i.slot->style == Style::Art);
    CHECK(lit("PC-1600", {}).empty());
}

// Every colour the LCD layouts name is the chrome's.
TEST(test_lcd_colours_in_chrome) {
    for (const char* model : {"PC-1500", "PC-1600"}) {
        const shell::DotMatrixLayout& l = cu1600::lcd::layoutFor(ModelId{model});
        CHECK(cu1600::sharpChrome().light.find(l.background) != nullptr);
        CHECK(cu1600::sharpChrome().light.find(l.ink) != nullptr);
        CHECK(cu1600::sharpChrome().dark->find(l.background) != nullptr);
    }
}

} // namespace
