#pragma once
#include "sessions/Value.hpp"
#include "shell/Inputs.hpp"
#include "shell/MenuModel.hpp"
#include "shell/ShellProduct.hpp"
#include <limits>
#include <string>
#include <vector>

// The control bar: groups left to right, inside a group the descriptor order. The
// shell reads no product entry: a product's own control goes into the group
// it names (Qt6 Shell::addBarControl, React `extra`). barFit is mirrored
// in shellModel.js (calcuShellBarFit): the page measures and fits at once.

namespace calcu::shell {

struct BarControl {
    enum class Kind { ModelPicker, SlotPicker, PlaceButton, PlacePicker, Media, More };
    Kind kind = Kind::ModelPicker;
    std::string id;           // "model", a place, a media place
    std::string label;        // "1:" before a slot when the model has more than one; the peripheral's name on a button; a media place's ("X:")
    std::string icon;         // drawn before the label: More's "⋯"
    // A picker: what it shows closed where the product wants it short
    // (shortShown): the model's bar name, the chosen entry's ID ("ML"), "—"
    // for none. A module slot's media picker shows the topic's `short`.
    std::string shown;
    bool shortShown = false;
    // The model picker of a product with model groups: its choices have a
    // second level (modelItems with `startsDefault`), their labels are the
    // full names, `shown` is the running model.
    bool twoLevels = false;
    bool plugged = false;     // a button: shown as pressed
    // The bar may leave it out where its room is too narrow: a menu (and
    // More) has it too. The model picker and the places' controls.
    bool droppable = false;
    // A picker: its empty entry ("No printer") and what fits; a button: its
    // one choice; More: moreItems().
    std::vector<MenuItem> choices;
    sessions::Value entry;    // the place or media place entry, for the media components' and the products' factories
    std::string mediumKind;   // Media: the kind, which picks the factory

    bool operator==(const BarControl&) const = default;
};

struct BarGroupModel {
    BarGroup group;
    std::vector<BarControl> controls;
    bool pushed = false;      // the room before it is taken up (End always; a spread bar's Media)

    bool operator==(const BarGroupModel&) const = default;
};

// The bar's groups. End holds More alone, pushed to the right edge on every
// bar; Load Preset… and Settings… are in it, so the bar has the same
// controls with or without a menu bar. Mobile keeps what is used while the
// machine runs: the model picker, the module slots and the media of the
// product's mobileBarMedia; the places go to More ▸ Peripherals, the other
// media to their submenus in More. The places of the product's pinOutsOnPaper are not on
// the bar.
std::vector<BarGroupModel> bar(const ShellInputs&, const ShellProduct&, Traits = {});

// The bar below a faceplate: its labels ("Crd", "Preset") only where the
// whole bar fits the faceplate's width with them; then as wide as the
// faceplate, wider only where the controls need more, and never wider than
// the room. Where even the bar without labels is wider than the room, its
// droppable controls leave it, the rightmost first (the controls left of
// it stay where they are), as few as make it fit; the labels go before
// any control. The frontend measures the bar with and without its labels
// as if every control were shown, and each droppable control (with the
// spacing it takes), in its own units, `droppable` in the order they go
// (right to left); the room defaults to none set.
struct BarFit {
    double width = 0;
    bool labels = false;
    std::size_t dropped = 0;   // the first this many of `droppable` are left out
};
BarFit barFit(double faceplate, double withoutLabels, double withLabels,
              double room = std::numeric_limits<double>::infinity(),
              const std::vector<double>& droppable = {});

// What the paper panel shows where the paper would start while no printer
// is attached.
inline constexpr const char* kNoPrinterAttached = "No printer attached.";

// The panels the control state lists (the paper panel always),
// each with its owner's peripheral ID or none.
// A control of the paper's owner (the control state's, at the owner's
// place): a key held while pressed or a switch, its labels (the short one
// where the row is compact).
struct PanelControl {
    std::string id;
    bool key = false;   // else a switch
    bool on = false;
    std::string label, shortLabel;
    bool operator==(const PanelControl&) const = default;
};

struct Panel {
    std::string kind;    // "paper"
    std::string owner;   // the peripheral ID; empty: none
    std::string ownerPlace;
    bool ownerConnected = false;   // the owner is plugged in; out, its paper stays and its name is dimmed
    std::string hint;    // the paper panel without an owner: kNoPrinterAttached

    // The paper panel: the controls of the places of the product's pinOutsOnPaper, as the
    // bar would have them (a place button or picker).
    std::vector<BarControl> places;
    // The paper panel: its owner's controls, in their order.
    std::vector<PanelControl> controls;
};
std::vector<Panel> panels(const ShellInputs&, const ShellProduct&);
// Whether a printer owns the paper panel the control state lists (a
// panel's `owner` as panels() reads it): the panel row's paperOwned.
bool paperOwned(const sessions::Value& controlState);

} // namespace calcu::shell
