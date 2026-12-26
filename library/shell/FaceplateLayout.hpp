#pragma once
#include "sessions/Value.hpp"
#include "shell/DotMatrixLayout.hpp"
#include "shell/HitMap.hpp"
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// A faceplate drawn from a picture: the art's size, the LCD's rectangle, a
// rectangle per key and per switch, all in the art's own pixels (a product's
// key table, kept as raw pixels so that it reads as a transcription of the
// art; a generator writes it, tools/faceplate/keys.py). Where the art, the
// keys, the switches and the LCD land in a pane of a given size: the art
// letterbox-fitted (aspect kept, centred), each rectangle scaled into pane
// pixels, truncated to whole pixels.

namespace calcu::shell {

// The colour a held key is drawn over with (the chrome's `more`).
namespace colour {
inline constexpr std::string_view kKeyPressed = "key-pressed";
} // namespace colour

struct KeyRect {
    const char* name;   // the key's name in the product's key vocabulary
    double x, y, w, h;  // art pixels
};

// A switch of the machine on the faceplate: one of the machine's own
// controls (`set-control` without a peripheral), not a key. The art shows it
// in one position; while it is in another, that one's overlay is drawn on its
// rectangle: a picture of exactly that rectangle, a file next to the art. A
// press on the rectangle moves it to its next position (peripherals::kStep).
struct SwitchPicture {
    const char* position;  // peripherals::positionOf's name: a switch's "on" and "off", a slide's own
    const char* overlay;   // the file name; nullptr: the art shows it so
};
struct FaceplateSwitch {
    const char* name;     // the control's ID
    double x, y, w, h;    // art pixels
    const SwitchPicture* positions;
    std::size_t positionCount;
};

// The overlay of the switch in `position`; nullptr where the art shows it so
// or the position is unknown.
const char* overlayAt(const FaceplateSwitch&, std::string_view position);

struct FaceplateLayout {
    double imageWidth;
    double imageHeight;
    KeyRect lcdRect;
    const KeyRect* keys;
    std::size_t keyCount;
    const FaceplateSwitch* switches;   // none: nullptr, 0
    std::size_t switchCount;
};

struct PaneRect {
    int x = 0, y = 0, w = 0, h = 0;
    bool valid() const { return w > 0 && h > 0; }
};

struct FittedLayout {
    PaneRect art;                    // the letterboxed art
    std::vector<PaneRect> keys;      // parallel to FaceplateLayout::keys
    PaneRect lcd;
    std::vector<PaneRect> switches;  // parallel to FaceplateLayout::switches
};

// Empty (art invalid, no keys) for a zero-sized pane.
FittedLayout fitLayout(const FaceplateLayout&, int paneWidth, int paneHeight);

// Index of the key named `name`, or -1.
int keyIndex(const FaceplateLayout&, std::string_view name);

// Which key to draw pressed while `name` is held: the key of that name whose
// rectangle holds (artX, artY), the last pointer press in art pixels, or else
// the first of that name. Several keys can share a name (two SHIFT keys that
// are one machine key); the press tells which one was touched.
int heldKeyIndex(const FaceplateLayout&, std::string_view name, double artX, double artY);

// Index of the switch whose rectangle holds (artX, artY), or -1.
int switchAt(const FaceplateLayout&, double artX, double artY);

// heightForWidth for a pane that keeps the art's aspect ratio.
int heightForWidth(const FaceplateLayout&, int width);

// The shell's hit map of the faceplate in art pixels (the scale is the art's
// shown width over its width); the display area is the LCD; `distance` in
// logical pixels. The switches are not in it: a press on one is the
// faceplate's own (switchAt).
HitMap hitMap(const FaceplateLayout&, double distance);

// The Web's form of a model's faceplate: {model, width, height (the art's
// size), the hit map's form (distance, display, keys; ValueForms), lcd: the
// dot-matrix layout's form, switches: [{name, x, y, w, h, positions:
// [{position, overlay: "" as the art}]}]}.
sessions::Value faceplateValue(std::string_view model, const FaceplateLayout&, double distance,
                               const DotMatrixLayout& lcd);

} // namespace calcu::shell
