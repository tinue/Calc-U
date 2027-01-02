// A cue card's texts: the markup (app/CueCardMarkup) and the drawing every
// frontend paints (app/CueCardDrawing). docs/formats/cue-card.md §4.

#include "TestHarness.hpp"
#include "../app/CueCardDrawing.hpp"
#include "../app/CueCardFont.hpp"
#include "../app/CueCardMarkup.hpp"
#include "../app/CueCardYaml.hpp"
#include "formats/Yaml.hpp"
#include <algorithm>
#include <cmath>

using namespace cu59;

namespace {

using Kind = CueCardDrawItem::Kind;
constexpr double kW = 800, kH = 170;

CueCardContent solid() {
    CueCardContent c;
    c.template_ = CueCardTemplate::SolidState;
    return c;
}
std::vector<CueCardDrawItem> texts(const CueCardContent& c) {
    std::vector<CueCardDrawItem> out;
    for (auto& i : cueCardDrawing(c, kW, kH)) if (i.kind == Kind::Text) out.push_back(i);
    return out;
}
std::vector<CueCardDrawItem> ofLabel(const std::string& s) {
    CueCardContent c = solid();
    c.labels[7] = s;
    return texts(c);
}
int dividers(const CueCardContent& c) {
    int n = 0;
    for (auto& i : cueCardDrawing(c, kW, kH)) n += i.kind == Kind::Rect && i.color == kCueCardDividerColor;
    return n;
}
double right(const CueCardDrawItem& i) { return i.x + cueCardTextWidth(i.text, i.size) * i.scaleX; }

} // namespace

TEST(cue_card_scripts_are_smaller_letters_moved) {
    const auto t = ofLabel("X_{CRIT}");
    CHECK_EQ(t.size(), std::size_t{2});
    if (t.size() != 2) return;
    CHECK_EQ(t[0].text, std::string("X"));
    CHECK_EQ(t[1].text, std::string("CRIT"));
    CHECK(t[1].size < t[0].size && t[1].y > t[0].y && std::abs(t[1].x - right(t[0])) < 0.01);
    const auto up = ofLabel("e^{2x+1}");
    CHECK(up.size() == 2 && up[1].text == "2x+1" && up[1].y < up[0].y);
}

TEST(cue_card_scripts_that_follow_each_other_share_their_place) {
    for (const char* s : {"a_{ij}^{-1}", "a_{i}_{j}^{-1}", "aᵢⱼ⁻¹"}) {   // the last: a file with UTF-8's characters
        const auto t = ofLabel(s);
        CHECK_EQ(t.size(), std::size_t{3});
        if (t.size() != 3) continue;
        CHECK(t[1].text == "ij" && t[2].text == "-1");
        CHECK_EQ(t[1].x, t[2].x);
        CHECK(t[1].y > t[0].y && t[2].y < t[0].y);
    }
}

TEST(cue_card_lines_of_bars_roots_and_keys) {
    auto lines = [](const std::string& s) {
        CueCardContent c = solid();
        c.labels[7] = s;
        std::vector<CueCardDrawItem> out;
        for (auto& i : cueCardDrawing(c, kW, kH)) if (i.kind == Kind::Line) out.push_back(i);
        return out;
    };
    for (const char* s : {"\\bar{x}", "x\u0305"}) {
        const auto l = lines(s);
        CHECK(l.size() == 1 && l[0].points.size() == 2 && l[0].points[0].y == l[0].points[1].y);
    }
    CHECK(lines("\\angl{n}").size() == 1 && lines("\\root{X}{Y}").size() == 1 && lines("\\root{}{X}").size() == 1);
    // Every usual key has the same box.
    auto keyWidth = [&](const std::string& s) {
        const auto l = lines("\\key{" + s + "}");
        return l.size() == 1 && l[0].closed ? l[0].points[1].x - l[0].points[0].x : 0;
    };
    CHECK(keyWidth("SBR") > 0);
    for (const char* k : {"=", "CLR", "STO", "2nd", "R/S"}) CHECK(std::abs(keyWidth(k) - keyWidth("SBR")) < 1e-9);
}

TEST(cue_card_each_label_fits_its_own_cell) {
    CueCardContent c = solid();
    c.labels[5] = "Growth";
    c.labels[6] = "Data (+STO, -RCL)";
    c.labels[7] = std::string(60, 'W');
    const CueCardLayout& L = cueCardLayout(c.template_);
    const auto t = texts(c);
    CHECK_EQ(t.size(), std::size_t{4});
    if (t.size() != 4) return;
    CHECK(t[0].size == L.gridFontSize && t[0].scaleX == 1);   // its neighbours leave it alone
    CHECK(t[1].scaleX < 1);
    CHECK(t[2].size < t[1].size && t[3].text == "…");         // cut, not without end smaller
    for (std::size_t i = 0; i < 3; ++i)
        CHECK(t[i].x >= cueCardDividerX(L, 0, kW) - kW * L.cellWidthFraction * 1.1 + 0 && right(t[i]) <= cueCardDividerX(L, static_cast<int>(i), kW));
    CHECK(right(t[3]) <= cueCardDividerX(L, 2, kW) + 1e-6);
}

TEST(cue_card_title_stays_clear_of_the_id) {
    CueCardContent c = solid();
    c.title = std::string(70, 'M');
    c.id = "ML-16";
    const auto t = texts(c);   // the id first
    CHECK(t.size() >= 2 && t[0].text == "ML-16");
    for (std::size_t i = 1; i < t.size(); ++i) CHECK(right(t[i]) < t[0].x);
}

TEST(cue_card_dividers_in_empty_rows_and_not_in_merged_cells) {
    CueCardContent c = solid();
    CHECK_EQ(dividers(c), 8);
    c.labels[0] = "(MMDD.YYYY)";
    c.labels[1] = kCueCardInvisibleMarker;
    CHECK_EQ(dividers(c), 7);
    c.row2 = "text";
    CHECK_EQ(dividers(c), 3);
    c.template_ = CueCardTemplate::CueCard;   // its artwork has them
    CHECK_EQ(dividers(c), 0);
}

TEST(cue_card_lit_corner_is_drawn_last_with_its_bank) {
    CueCardContent c;
    c.template_ = CueCardTemplate::MagnetCard;
    c.bankLeft = 1;
    c.bankRight = 2;
    const auto d = cueCardDrawing(c, kW, kH, 1);
    CHECK(d.size() >= 3);
    if (d.size() < 3) return;
    const auto& corner = d[d.size() - 3];
    CHECK(corner.kind == Kind::Rect && corner.radiusRight > 0 && corner.radiusLeft == 0);
    CHECK(d[d.size() - 2].kind == Kind::Polygon);
    CHECK(d.back().kind == Kind::Text && d.back().text == "2" && d.back().color == 0);
}

TEST(cue_card_plain_text) {
    CHECK_EQ(cueCardPlainText("DIAGNOSTIC: \\key{SBR} \\key{=}"), std::string("DIAGNOSTIC: SBR ="));
    CHECK_EQ(cueCardPlainText("→A^{-1}, x_{i}"), std::string("→A⁻¹, xᵢ"));
    CHECK_EQ(cueCardPlainText("X_{CRIT}"), std::string("XCRIT"));
    CHECK_EQ(cueCardPlainText("\\bar{x}"), std::string("x\u0305"));
    CHECK_EQ(cueCardPlainText("P(\\stack{n}{r})"), std::string("P(n,r)"));
    // What is no markup stays as it is.
    for (const char* s : {"a_b", "\\key", "\\root{X}", "x^{2", "50 % {a}"}) CHECK_EQ(cueCardPlainText(s), std::string(s));
}

TEST(cue_card_markup_survives_being_written) {
    CueCardContent c;
    c.title = "# \\key{SBR}: a_{ij}";
    c.labels[0] = "X_{CRIT}";
    c.labels[6] = "\\root{X}{Y}";
    c.row2 = "";
    calcu::formats::YamlNode root;
    std::string error;
    CHECK(calcu::formats::parseYaml(writeStandAloneCueCard(c, 0), &root, &error));
    const auto back = readStandAloneCueCard(root, [](int, const std::string&) { CHECK(false); });
    CHECK(back && *back == c);
}
