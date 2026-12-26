// FaceplateLayout (the fit, the key index, the held key, the hit map and the
// Web's form) and DotMatrixLayout (the lit indicators, its form), on a made-up
// faceplate.
#include "TestHarness.hpp"
#include "shell/DotMatrixLayout.hpp"
#include "shell/FaceplateLayout.hpp"
#include <string>

using namespace calcu;
using namespace calcu::shell;

namespace {

// A 400 x 200 art: two keys side by side, a second "shift" below the first,
// the LCD across the top.
constexpr KeyRect kKeys[] = {
    {"shift", 20, 120, 60, 30},
    {"a", 100, 120, 60, 30},
    {"shift", 20, 160, 60, 30},
};
// A power switch right of the keys, drawn on in the art.
constexpr SwitchPicture kPower[] = {{"on", nullptr}, {"off", "x-power-off.png"}};
constexpr FaceplateSwitch kSwitches[] = {{"power", 200, 120, 40, 60, kPower, 2}};
const FaceplateLayout kLayout{400.0, 200.0, KeyRect{"lcd", 20, 10, 360, 90}, kKeys, 3, kSwitches, 1};

machine::DisplayOutput frameWith(std::initializer_list<const char*> lit) {
    machine::DisplayOutput frame;
    for (const char* name : {"RUN", "DE", "G", "RAD", "I", "II"}) {
        bool on = false;
        for (const char* l : lit) on = on || std::string(l) == name;
        frame.indicators.push_back({name, on, std::nullopt});
    }
    return frame;
}

} // namespace

TEST(faceplate_fit_letterboxes) {
    CHECK(!fitLayout(kLayout, 0, 100).art.valid());
    CHECK(fitLayout(kLayout, 0, 100).keys.empty());
    // A pane twice as wide as the art's aspect: bars left and right.
    FittedLayout f = fitLayout(kLayout, 800, 200);
    CHECK_EQ(f.art.x, 200);
    CHECK_EQ(f.art.y, 0);
    CHECK_EQ(f.art.w, 400);
    CHECK_EQ(f.art.h, 200);
    CHECK(f.keys.size() == 3);
    CHECK_EQ(f.keys[1].x, 300);
    CHECK_EQ(f.lcd.y, 10);
    // A taller pane: bars above and below, everything at half size.
    f = fitLayout(kLayout, 200, 300);
    CHECK_EQ(f.art.x, 0);
    CHECK_EQ(f.art.y, 100);
    CHECK_EQ(f.art.w, 200);
    CHECK_EQ(f.art.h, 100);
    CHECK_EQ(f.keys[1].x, 50);
    CHECK_EQ(f.keys[1].y, 160);
    CHECK_EQ(f.keys[1].w, 30);
    CHECK(f.switches.size() == 1);
    CHECK_EQ(f.switches[0].x, 100);
    CHECK_EQ(f.switches[0].y, 160);
    CHECK_EQ(f.switches[0].h, 30);
    CHECK_EQ(heightForWidth(kLayout, 1000), 500);
}

// A switch is found by its rectangle and is no key of the hit map.
TEST(faceplate_switch_at) {
    CHECK_EQ(switchAt(kLayout, 210, 170), 0);
    CHECK_EQ(switchAt(kLayout, 199, 170), -1);
    CHECK_EQ(switchAt(kLayout, 240, 170), -1);   // the right edge is outside
    CHECK_EQ(switchAt(kLayout, 130, 135), -1);   // a key
    CHECK(!keyAt(hitMap(kLayout, 0), 1.0, 210, 170));
    const FaceplateLayout none{400.0, 200.0, KeyRect{"lcd", 20, 10, 360, 90}, kKeys, 3, nullptr, 0};
    CHECK_EQ(switchAt(none, 210, 170), -1);
    CHECK(fitLayout(none, 400, 200).switches.empty());
}

// A switch of several positions: each one's overlay, none for the art's own.
TEST(faceplate_overlay_by_position) {
    static constexpr SwitchPicture kSlide[] = {{"off", "off.png"}, {"run", nullptr}, {"pro", "pro.png"}};
    constexpr FaceplateSwitch s{"slide", 0, 0, 10, 30, kSlide, 3};
    CHECK_EQ(std::string(overlayAt(s, "off")), std::string("off.png"));
    CHECK_EQ(std::string(overlayAt(s, "pro")), std::string("pro.png"));
    CHECK(overlayAt(s, "run") == nullptr);
    CHECK(overlayAt(s, "") == nullptr);
}

TEST(faceplate_hit_map_finds_the_key) {
    const HitMap m = hitMap(kLayout, 0);   // no distance: only a point inside a key hits it
    CHECK(keyAt(m, 1.0, 130, 135).value_or(machine::KeyId{}).value == "a");
    CHECK(keyAt(m, 1.0, 50, 175).value_or(machine::KeyId{}).value == "shift");   // the lower one
    CHECK(keyAt(m, 0.5, 65, 67).value_or(machine::KeyId{}).value == "a");       // at half size
    CHECK(!keyAt(m, 1.0, -190, 10));   // off the art
    CHECK(!keyAt(m, 1.0, 90, 135));    // between the keys
    CHECK_EQ(keyIndex(kLayout, "a"), 1);
    CHECK_EQ(keyIndex(kLayout, "shift"), 0);
    CHECK_EQ(keyIndex(kLayout, "no-such-key"), -1);
}

// Two keys of one name: the one the press was on is drawn held, else the first.
TEST(faceplate_held_key_is_the_one_pressed) {
    CHECK_EQ(heldKeyIndex(kLayout, "shift", 50, 175), 2);
    CHECK_EQ(heldKeyIndex(kLayout, "shift", 50, 135), 0);
    CHECK_EQ(heldKeyIndex(kLayout, "shift", -1, -1), 0);
    CHECK_EQ(heldKeyIndex(kLayout, "shift", 130, 135), 0);   // a press on another key
    CHECK_EQ(heldKeyIndex(kLayout, "no-such-key", 0, 0), -1);
}

TEST(faceplate_hit_map_and_form) {
    const HitMap m = hitMap(kLayout, 24);
    CHECK(m.keys.size() == 3);
    CHECK(m.keys[2].first.value == "shift");
    CHECK_EQ(m.keys[2].second.y, 160.0);
    CHECK(m.display.has_value() && m.display->w == 360.0);
    CHECK_EQ(m.distance, 24.0);
    // The art's scale is 1: (130, 135) is on "a".
    CHECK(keyAt(m, 1.0, 130, 135).value().value == "a");

    DotMatrixLayout lcd;
    lcd.background = "lcd-glass";
    const sessions::Value v = faceplateValue("X-1", kLayout, 24, lcd);
    CHECK(v.find("model") && *v.find("model")->string() == "X-1");
    CHECK(v.find("width") && *v.find("width")->real() == 400.0);
    CHECK(v.find("keys") && v.find("keys")->elements()->size() == 3);
    CHECK(v.find("display") != nullptr);
    const sessions::Value* l = v.find("lcd");
    CHECK(l && l->find("background") && *l->find("background")->string() == "lcd-glass");
    const sessions::Value* s = v.find("switches");
    CHECK(s && s->elements() && s->elements()->size() == 1);
    if (!s || !s->elements() || s->elements()->size() != 1) return;
    const sessions::Value& power = s->elements()->front();
    CHECK(power.find("name") && *power.find("name")->string() == "power");
    CHECK(power.find("x") && *power.find("x")->real() == 200.0);
    const sessions::Value* at = power.find("positions");
    CHECK(at && at->elements() && at->elements()->size() == 2);
    if (!at || !at->elements() || at->elements()->size() != 2) return;
    const sessions::Value &on = at->elements()->front(), &off = at->elements()->back();
    CHECK(*on.find("position")->string() == "on" && on.find("overlay")->string()->empty());   // the art shows it on
    CHECK(*off.find("position")->string() == "off" && *off.find("overlay")->string() == "x-power-off.png");
}

TEST(dot_matrix_indicators_lit) {
    using K = DotMatrixIndicator::Kind;
    DotMatrixLayout l;
    const auto slot = [](K kind, std::vector<std::string> names, const char* caption) {
        DotMatrixIndicator i;
        i.kind = kind;
        i.names = std::move(names);
        i.caption = caption;
        return i;
    };
    l.indicators = {slot(K::Flag, {"RUN"}, "RUN"), slot(K::Join, {"DE", "G", "RAD"}, ""), slot(K::First, {"I", "II"}, ""),
                    slot(K::Always, {}, "*")};
    auto lit = litIndicators(l, frameWith({"RUN", "G", "RAD", "II"}));
    CHECK(lit.size() == 4);
    if (lit.size() != 4) return;
    CHECK(lit[0].text == "RUN" && lit[0].slot == &l.indicators[0]);
    CHECK(lit[1].text == "GRAD");
    CHECK(lit[2].text == "II");
    CHECK(lit[3].text == "*");
    lit = litIndicators(l, frameWith({"DE", "G", "I", "II"}));
    CHECK(lit.size() == 3);
    if (lit.size() != 3) return;
    CHECK(lit[0].text == "DEG");
    CHECK(lit[1].text == "I");   // the first lit one
    CHECK(litIndicators(l, frameWith({})).size() == 1);
}

// An indicator lit at the reading or only for moments since the last one is
// drawn at its brightness, a Join's at its brightest name's; one without a
// brightness, and Always, at full strength.
TEST(dot_matrix_indicators_carry_their_brightness) {
    using K = DotMatrixIndicator::Kind;
    DotMatrixLayout l;
    const auto slot = [](K kind, std::vector<std::string> names, const char* caption) {
        DotMatrixIndicator i;
        i.kind = kind;
        i.names = std::move(names);
        i.caption = caption;
        return i;
    };
    l.indicators = {slot(K::Flag, {"BUSY"}, "BUSY"), slot(K::Join, {"DE", "G"}, ""), slot(K::Flag, {"RUN"}, "RUN"),
                    slot(K::Always, {}, "*")};
    machine::DisplayOutput o;
    o.indicators = {{"BUSY", false, 0.004f}, {"DE", true, 0.25f}, {"G", true, 0.75f}, {"RUN", true, std::nullopt}};
    auto lit = litIndicators(l, o);
    CHECK(lit.size() == 4);
    if (lit.size() != 4) return;
    CHECK(lit[0].text == "BUSY" && lit[0].brightness == 0.004f);   // off at the reading, lit for moments
    CHECK(lit[1].text == "DEG" && lit[1].brightness == 0.75f);
    CHECK(lit[2].brightness == 1.0f && lit[3].brightness == 1.0f);
    o.indicators[0].brightness = 0.0f;
    CHECK(litIndicators(l, o).size() == 3);
}
