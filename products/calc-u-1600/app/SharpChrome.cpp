#include "SharpChrome.hpp"

#include "LcdLayout1403.hpp"
#include "app/LcdLayout.hpp"
#include "shell/FaceplateLayout.hpp"

namespace cu1600 {

using calcu::shell::Colour;
namespace colour = calcu::shell::colour;

namespace {

Colour grey(int v, int a = 255) { return Colour{v, v, v, a}; }

// The palette of the Sharp products, shared with calc-u.org/1600 and
// Sharp-Data-Exchange: the faceplate's aluminium as the ground, the display
// band's brown for panel headers, the PC-1600's legend orange (#d4683a) as
// the accent, the CL key's red for a problem's fill and a plugged lamp, the
// PC-1403H's "32KB" badge amber for warnings.
calcu::shell::ChromeColours light() {
    calcu::shell::ChromeColours k;
    k.window = Colour::rgb(0xbcc1c6);
    k.text = Colour::rgb(0x161616);
    k.textDim = Colour{22, 22, 22, 115};
    k.header = Colour::rgb(0x443a31);
    k.headerText = Colour::rgb(0xecebe7);
    k.buttonBar = Colour::rgb(0xd3d6d9);
    k.pill = Colour::rgb(0xcfd3d7);
    k.pillHover = Colour::rgb(0xdcdfe2);
    k.pillPressed = Colour::rgb(0xa6a8aa);
    k.pillOff = Colour::rgb(0xd3d6d9);
    k.pillText = Colour::rgb(0x161616);
    k.pillTextOff = Colour{22, 22, 22, 115};
    k.output = Colour::rgb(0xeef0f2);
    k.outputText = Colour::rgb(0x161616);
    k.outputBorder = Colour::rgb(0x9a9ea3);
    k.plugged = Colour::rgb(0xc5353c);
    k.unplugged = Colour::rgb(0x7f848a);
    k.more = {
        {std::string(colour::kControl), Colour::rgb(0xdcdfe2)},
        {std::string(colour::kControlHover), Colour::rgb(0xe4e6e8)},
        {std::string(chrome::kControlPressed), Colour::rgb(0xc3c7cb)},
        {std::string(chrome::kSeparator), Colour::rgb(0x9a9ea3)},
        {std::string(colour::kAccent), Colour::rgb(0xd4683a)},
        {std::string(colour::kAccentText), Colour::rgb(0x151210)},
        {std::string(colour::kHint), Colour::rgb(0x33373b)},
        {std::string(colour::kConnected), Colour::rgb(0x2f5e24)},
        {std::string(colour::kTableRow), Colour::rgb(0xe4e7ea)},
        {std::string(colour::kMenu), Colour{230, 231, 233, 250}},
        {std::string(colour::kMenuText), Colour::rgb(0x161616)},
        {std::string(colour::kMenuBorder), Colour::rgb(0x7f848a)},
        {std::string(colour::kMenuHover), Colour::rgb(0xd4683a)},
        {std::string(colour::kMenuHoverText), Colour::rgb(0x151210)},
        {std::string(colour::kLink), Colour::rgb(0x7a2418)},
        {std::string(colour::kLampOff), Colour::rgb(0x7f848a)},
        {std::string(colour::kLampOn), Colour::rgb(0x7fbf6a)},   // lit, so the same in both appearances
        {std::string(colour::kKeyPressed), grey(255, 64)},
        // The LCD's glass and ink, whatever the appearance (app/LcdLayout); the
        // SC61860 models' below.
        {std::string(lcd::kPC1500Background), Colour{150, 158, 142}},
        {std::string(lcd::kPC1600Background), Colour{156, 168, 149}},
        {std::string(lcd::kInk), Colour::rgb(0x202818)},
        {std::string(colour::kScrim), grey(0, 31)},
        {std::string(colour::kShadow), grey(0, 46)},
        {std::string(colour::kAlert), Colour::rgb(0x8f2a22)},
        {std::string(colour::kBanner), Colour::rgb(0xf6e2c0)},
        {std::string(colour::kBannerText), Colour::rgb(0x6b4300)},
        {std::string(colour::kBannerBorder), Colour::rgb(0xee9820)},
        {std::string(colour::kPaper), grey(255)},   // white whatever the appearance: the pens' inks
        {std::string(colour::kPaperText), Colour::rgb(0x1d1d1f)},
        {std::string(colour::kPaperOwnerOff), grey(0, 63)},   // the header text at 45 %
    };
    for (auto& c : c1403::lcd::chromeColours()) k.more.push_back(std::move(c));
    return k;
}

// The same palette dark: a brown-black ground; the band, the accent, the
// amber and the LCD stay as they are.
calcu::shell::ChromeColours dark() {
    calcu::shell::ChromeColours k = light();
    k.window = Colour::rgb(0x1c1916);
    k.text = Colour::rgb(0xecebe7);
    k.textDim = Colour{236, 235, 231, 100};
    k.headerText = Colour::rgb(0xecebe7);
    k.setNamed(colour::kPaperOwnerOff, grey(255, 68));
    k.buttonBar = Colour::rgb(0x2f2924);
    k.pill = Colour::rgb(0x4d453e);
    k.pillHover = Colour::rgb(0x5c5249);
    k.pillPressed = Colour::rgb(0x36302a);
    k.pillOff = Colour::rgb(0x2f2924);
    k.pillText = Colour::rgb(0xecebe7);
    k.pillTextOff = Colour{236, 235, 231, 100};
    k.output = Colour::rgb(0x36302a);
    k.outputText = Colour::rgb(0xecebe7);
    k.outputBorder = Colour::rgb(0x4f463d);
    k.unplugged = Colour::rgb(0x5c5249);
    k.setNamed(colour::kControl, Colour::rgb(0x36302a));
    k.setNamed(colour::kControlHover, Colour::rgb(0x463e36));
    k.setNamed(chrome::kControlPressed, Colour::rgb(0x2a2521));
    k.setNamed(chrome::kSeparator, Colour::rgb(0x4f463d));
    k.setNamed(colour::kHint, Colour::rgb(0xc9c3ba));
    k.setNamed(colour::kConnected, Colour::rgb(0x9cc78a));
    k.setNamed(colour::kTableRow, Colour::rgb(0x2f2924));
    k.setNamed(colour::kMenu, Colour{38, 34, 31, 250});
    k.setNamed(colour::kMenuText, Colour::rgb(0xecebe7));
    k.setNamed(colour::kMenuBorder, Colour::rgb(0x5c5249));
    k.setNamed(colour::kLink, Colour::rgb(0xf0936a));
    k.setNamed(colour::kLampOff, Colour::rgb(0x5c5249));
    k.setNamed(colour::kAlert, Colour::rgb(0xe8846a));
    k.setNamed(colour::kBanner, Colour::rgb(0x3d2e14));
    k.setNamed(colour::kBannerText, Colour::rgb(0xf4c070));
    return k;
}

calcu::shell::Chrome make() {
    calcu::shell::Chrome c;
    c.light = light();
    c.dark = dark();
    calcu::shell::ChromeSizes& s = c.sizes;
    // INSPECTOR, the paper panel and the CE-158 printer side by side.
    s.panelHeaderHeight = 28;
    s.panelButtonsHeight = 40;
    s.panelInset = 6;
    s.barHeight = 40;
    s.barGap = 6;
    s.barPills = true;
    s.slotPickerEm = 12;   // the longest name ("RAM card 32 KB") and the arrows, whatever it shows
    // The view rule (shell::view): the panels' row below the wide
    // faceplate, at least this high; none beside it.
    s.panelsMinHeight = 200;
    s.panelsMinWidth = 0;
    // Upright, a phone's faceplate is too narrow for the keys (at most
    // 440 points), a tablet's is not (from 744): below this width, the
    // panels alone on mobile. The limit is that of the closest letter keys,
    // the PC-1360's and the PC-1350's: as far apart as the PC-1600's are at 600 points
    // (a pitch of 247 of 4000 art units, 37.05 points), 141.6 of its 2592
    // units: 2592 * 37.05 / 141.6 = 678 points.
    s.faceplateUsableWidth = 678;
    // The inspector (the debugger) beside the paper in that row: the
    // window at least this wide; narrower, one of them at a time.
    s.debuggerMinWidth = 700;
    return c;
}

} // namespace

const calcu::shell::Chrome& sharpChrome() {
    static const calcu::shell::Chrome c = make();
    return c;
}

std::vector<std::string_view> sharpChromeNames() {
    using namespace chrome;
    std::vector<std::string_view> names{kControlPressed, kSeparator,
                                        colour::kKeyPressed, lcd::kPC1500Background,
                                        lcd::kPC1600Background, lcd::kInk};
    for (const auto& p : c1403::faceplate::plates())
        for (std::string_view n : {p.glassColour, p.inkColour})
            if (std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n);
    for (std::string_view n : calcu::shell::shellColourNames()) names.push_back(n);
    for (std::string_view n : calcu::shell::settingsColourNames()) names.push_back(n);
    return names;
}

} // namespace cu1600
