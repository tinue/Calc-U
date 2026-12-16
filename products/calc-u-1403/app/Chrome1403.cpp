#include "Chrome1403.hpp"

#include <cstdint>
#include <string>

#include "Faceplate1403Layout.hpp"
#include "LcdLayout1403.hpp"
#include "shell/FaceplateLayout.hpp"

namespace c1403 {

using calcu::shell::Colour;
namespace colour = calcu::shell::colour;

namespace {

Colour of(const faceplate::Rgba& c) { return Colour{c.r, c.g, c.b, c.a}; }

// The faceplate generator's case and print colours (faceplate/build_svg.py,
// tools/faceplate/svgkit.py).
constexpr std::uint32_t kAlu = 0xb9bec4;         // ALU: the plate
constexpr std::uint32_t kAluEdge = 0x8d9298;     // ALU_EDGE
constexpr std::uint32_t kBand = 0xa7a49d;        // BAND: the printed bands
constexpr std::uint32_t kPanel = 0xbdb6a8;       // PANEL: the warm grey panels
constexpr std::uint32_t kKeyFace = 0xc3c0ba;     // the grey key: face, face top, skirt, label
constexpr std::uint32_t kKeyTop = 0xd2cfc9;
constexpr std::uint32_t kKeySkirt = 0x9d9a94;
constexpr std::uint32_t kKeyLabel = 0x121212;
constexpr std::uint32_t kBlackPrint = 0x1e1e1e;  // BLACK_PRINT
constexpr std::uint32_t kRedPrint = 0xa9443a;    // RED_PRINT
constexpr std::uint32_t kRedKey = 0xee5530;      // the red key (C-CE)
constexpr std::uint32_t kLogoRule = 0xc46c34;    // the orange rule under the logo
constexpr std::uint32_t kBezelLight = 0x6f6557;  // the bezel's three stops
constexpr std::uint32_t kBezelMid = 0x5a5044;
constexpr std::uint32_t kBezelDark = 0x3c3328;
constexpr std::uint32_t kBrownFace = 0x3d3123;   // the brown key: face, face top, skirt, label
constexpr std::uint32_t kBrownTop = 0x54452f;
constexpr std::uint32_t kBrownSkirt = 0x2a2219;
constexpr std::uint32_t kBrownLabel = 0xf4f3ef;
constexpr std::uint32_t kBlueLabel = 0x4db6ee;   // BLUE_LABEL

// A glass's LCD colours, whatever the appearance: the art's own glass (clear)
// and its palette's ink.
void addLcd(calcu::shell::ChromeColours& k, const lcd::Colours& names, const faceplate::LcdPalette& lcd) {
    k.more.push_back({std::string(names.glass), Colour{0, 0, 0, 0}});
    k.more.push_back({std::string(names.ink), of(lcd.dotOn)});
}

calcu::shell::ChromeColours light() {
    calcu::shell::ChromeColours k;
    k.window = Colour::rgb(kAlu);
    k.text = Colour::rgb(kBlackPrint);
    k.textDim = Colour::rgb(kBlackPrint, 0.45);
    k.header = Colour::rgb(kPanel);
    k.headerText = Colour::rgb(kBlackPrint);
    k.buttonBar = Colour::rgb(kBand);
    k.pill = Colour::rgb(kKeyFace);
    k.pillHover = Colour::rgb(kKeyTop);
    k.pillPressed = Colour::rgb(kKeySkirt);
    k.pillOff = Colour::rgb(kKeyFace, 0.5);
    k.pillText = Colour::rgb(kKeyLabel);
    k.pillTextOff = Colour::rgb(kKeyLabel, 0.45);
    k.output = Colour::rgb(kKeyTop);
    k.outputText = Colour::rgb(kBlackPrint);
    k.outputBorder = Colour::rgb(kAluEdge);
    k.plugged = Colour::rgb(kRedKey);
    k.unplugged = Colour::rgb(kAluEdge, 0.6);
    k.more = {
        {std::string(colour::kKeyPressed), Colour::grey(1, 0.25)},
        {std::string(colour::kMenu), Colour::rgb(kKeyTop)},
        {std::string(colour::kMenuText), Colour::rgb(kBlackPrint)},
        {std::string(colour::kMenuBorder), Colour::rgb(kAluEdge)},
        {std::string(colour::kMenuHover), Colour::rgb(kBezelMid)},
        {std::string(colour::kMenuHoverText), Colour::rgb(kBrownLabel)},
        {std::string(colour::kLink), Colour::rgb(kRedPrint)},
        {std::string(colour::kScrim), Colour::grey(0, 0.25)},
        {std::string(colour::kShadow), Colour::grey(0, 0.3)},
        {std::string(colour::kAlert), Colour::rgb(kRedPrint)},
        {std::string(colour::kBanner), Colour::rgb(kPanel)},
        {std::string(colour::kBannerText), Colour::rgb(kBlackPrint)},
        {std::string(colour::kBannerBorder), Colour::rgb(kLogoRule)},
        {std::string(colour::kPaper), Colour::grey(1)},   // white whatever the appearance
        {std::string(colour::kPaperText), Colour::rgb(kBlackPrint)},
        {std::string(colour::kPaperOwnerOff), k.headerText.withAlpha(0.45)},
        // The Web bar's pickers and buttons as the Qt bar's pills.
        {std::string(colour::kControl), k.pill},
        {std::string(colour::kControlHover), k.pillHover},
        // A drive's lamp: the CE-140F's green, off as the faceplate's grey.
        {std::string(colour::kLampOff), Colour::rgb(kAluEdge)},
        {std::string(colour::kLampOn), Colour::rgb(0x2ecc40)},
    };
    addLcd(k, lcd::kPc1403Colours, faceplate::pc1403Lcd().palette);
    addLcd(k, lcd::kPc1401Colours, faceplate::pc1401Lcd().palette);
    addLcd(k, lcd::kPc1360Colours, faceplate::pc1360Lcd().palette);
    return k;
}

calcu::shell::ChromeColours dark() {
    calcu::shell::ChromeColours k = light();
    k.window = Colour::rgb(kBezelDark);
    k.text = Colour::rgb(kBrownLabel);
    k.textDim = Colour::rgb(kBrownLabel, 0.45);
    k.header = Colour::rgb(kBezelMid);
    k.headerText = Colour::rgb(kBrownLabel);
    k.setNamed(colour::kPaperOwnerOff, k.headerText.withAlpha(0.45));
    k.buttonBar = Colour::rgb(kBezelLight);
    k.pill = Colour::rgb(kBrownFace);
    k.pillHover = Colour::rgb(kBrownTop);
    k.pillPressed = Colour::rgb(kBrownSkirt);
    k.pillOff = Colour::rgb(kBrownFace, 0.5);
    k.pillText = Colour::rgb(kBrownLabel);
    k.pillTextOff = Colour::rgb(kBrownLabel, 0.45);
    k.output = Colour::rgb(kBrownSkirt);
    k.outputText = Colour::rgb(kBrownLabel);
    k.outputBorder = Colour::rgb(kBezelLight);
    k.setNamed(colour::kControl, k.pill);
    k.setNamed(colour::kControlHover, k.pillHover);
    k.setNamed(colour::kMenu, Colour::rgb(kBezelMid));
    k.setNamed(colour::kMenuText, Colour::rgb(kBrownLabel));
    k.setNamed(colour::kMenuBorder, Colour::rgb(kBezelLight));
    k.setNamed(colour::kMenuHover, Colour::rgb(kBrownTop));
    k.setNamed(colour::kLink, Colour::rgb(kBlueLabel));
    k.setNamed(colour::kAlert, Colour::rgb(kRedKey));
    k.setNamed(colour::kBanner, Colour::rgb(kBrownFace));
    k.setNamed(colour::kBannerText, Colour::rgb(kBrownLabel));
    return k;
}

calcu::shell::Chrome make() {
    calcu::shell::Chrome c;
    c.light = light();
    c.dark = dark();
    calcu::shell::ChromeSizes& s = c.sizes;
    s.panelHeaderHeight = 28;
    s.panelButtonsHeight = 40;
    s.panelInset = 6;
    s.barHeight = 40;
    s.barGap = 6;
    s.barPills = true;
    s.slotPickerEm = 12;   // a fresh card's name ("RAM card 32 KB") and the arrows, whatever it shows
    // The view rule (shell::view), as for Calc-U-1600's landscape faceplate:
    // the panels' row below the wide faceplate, a header, a button bar and
    // some lines high at least; none beside it.
    s.panelsMinHeight = 200;
    s.panelsMinWidth = 0;
    // Upright, the faceplate is usable where its letter keys are as far
    // apart as Calc-U-1600's are at its own limit (600 points, a key pitch
    // of 247 of 4000 art units: 37.05 points). The PC-1403H's letter keys
    // lie 150.67 of 2576 units apart (Q to R, app/Faceplate1403Layout), so
    // 2576 * 37.05 / 150.67 = 634 points; the PC-1360's 141.6 of 2592, so
    // 2592 * 37.05 / 141.6 = 678 points, the closer of the two. A tablet
    // upright (from 744) shows the faceplate; a phone upright (at most 440)
    // the panels alone where there are panels to show, else the faceplate as
    // large as it fits.
    s.faceplateUsableWidth = 678;
    // The INSPECTOR beside the paper in that row (shell::panelRow): the
    // window at least this wide, as Calc-U-1600's; narrower, one of them
    // at a time.
    s.debuggerMinWidth = 700;
    return c;
}

} // namespace

const calcu::shell::Chrome& chrome1403() {
    static const calcu::shell::Chrome c = make();
    return c;
}

std::vector<std::string_view> chrome1403Names() {
    std::vector<std::string_view> names{colour::kKeyPressed};
    for (const lcd::Colours& c : {lcd::kPc1403Colours, lcd::kPc1401Colours, lcd::kPc1360Colours})
        for (std::string_view n : {c.glass, c.ink}) names.push_back(n);
    for (std::string_view n : calcu::shell::shellColourNames()) names.push_back(n);
    return names;
}

} // namespace c1403
