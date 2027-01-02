#pragma once
#include "sessions/Messages.hpp"
#include "sessions/Value.hpp"
#include "shell/Inputs.hpp"
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

// What a product gives the shell: its name and texts, the labels of
// its variant menus, the marks of module slots and of places without a
// control, and its own menu items. The shell names no model and no
// product; all of that comes from here.

namespace calcu::shell {

// The menu groups a product item goes into.
// MachineModule: the section of Module ▸, after it (ShellProduct::moduleMenu).
enum class MenuGroup { FileOpen, FileKinds, FileMedia, FileEnd, Edit, MachineModule, MachineEnd, Help };
// The groups of the control bar, left to right.
enum class BarGroup { AfterModel, Slots, Places, Media, End };

struct ProductItem {
    MenuGroup group = MenuGroup::FileKinds;
    std::string id, label;   // id: stable, for the object name `item-<id>`
    // A product entry of the control state ({available, reason, label?})
    // that says whether the item can be used now, and its label where it
    // gives one; empty: always, with `label`.
    std::string entry;
    // The item exists only while the control state lists `entry` (the
    // session leaves out what its host cannot do: Host Drive… on the Web).
    bool onlyWithEntry = false;
    std::function<void()> act;
    // The item exists while the control state lists this media place, and
    // is enabled exactly when its `insert` is. Empty: none.
    std::string mediaPlace = {};
    // A command of the session in place of `act`: sent when chosen, a
    // refusal shown as a notice. The model carries it, so the item works on
    // every frontend that draws the model.
    sessions::CommandName command = {};
    sessions::Value args = {};
    // A toggle or a choice that follows a state topic of the session:
    // checkable, checked while the topic's member `key` equals `equals`.
    // Chosen while checked, it sends `checkedArgs` (a toggle turned off);
    // without them nothing (a choice: it is what runs).
    struct Check {
        sessions::TopicName topic;
        std::string key;
        sessions::Value equals;
        sessions::Value checkedArgs = {};
    };
    std::optional<Check> checkedBy = {};
    // A submenu of these items in place of an action.
    std::vector<ProductItem> children = {};
    // A submenu whose items a state topic of the session gives: {available,
    // reason, items: [{id, label, command, args, checked, available,
    // reason}]}, in order; an item without `id` is a separator, one without
    // `checked` is not checkable, a checked one sends nothing. Not available
    // (or no topic yet), the submenu is disabled.
    std::optional<sessions::TopicName> childrenFrom = {};
};

struct ShellProduct {
    std::string name, version, build;               // "Calc-U-1600"
    std::string buildTime;                          // when it was built, "2026-11-24T12:01:37Z"; empty: unknown
    std::string package;                            // "DMG", "self-built"; empty: no row (the Web)
    std::string helpUrl;                            // "https://calc-u.org/1600/"; empty: Help disabled (no help yet)
    std::string aboutLabel;                         // empty: "About <name>"
    std::vector<std::string> aboutLines;            // the texts in order
    std::vector<std::pair<std::string, std::string>> aboutLinks;   // label, address
    std::map<std::string, std::string> variantLabels;   // model or peripheral ID → submenu label
    // Model ID → its name on the bar's model picker, short so the bar fits
    // beside the faceplate; a model not listed shows its ID. The menus
    // keep the ID.
    std::map<std::string, std::string> barModelLabels;
    // Media place ID → the label before its control on the bar ("X:");
    // none: no label.
    std::map<std::string, std::string> mediaPlaceLabels;
    // The bar as the iOS app draws it: the media group in the middle (else
    // packed left after the places; End is at the right edge on every bar), and each picker
    // showing its short text when closed (the model's bar name, a module's
    // ID) instead of the chosen entry's label. The bar model carries both
    // (BarGroupModel::pushed, BarControl::shortShown).
    bool barSpread = false;
    bool barShortPickers = false;
    std::string presetFilter;                       // the file dialog's filter for Load Preset…
    // The Web's Upload Preset…: an accept list (".ti59,.yaml") of the presets
    // and every file a preset can name. A page has no folder to look in, so
    // the preset is chosen together with its files.
    std::string presetUploads;
    // Edit items the product has: Copy Screen (each frontend draws the
    // screen, so each brings its act) and Paste Text (the shell's).
    bool copyScreen = false;
    // Model ID → why Copy Screen is disabled on it; a model not listed has it.
    std::map<std::string, std::string> noCopyScreen;
    bool pasteText = false;
    // Model ID → the key of [folders] File ▸ Host Drive… starts in on it: models
    // that cannot read each other's files have folders of their own.
    std::map<std::string, std::string> hostDriveFolders;
    std::set<std::string> moduleSlotPinOuts;        // the pin-outs of module slots
    std::set<std::string> placesWithoutControl;     // "host-drive"
    // Set, Machine has a section with Module ▸ (the entries of the module
    // slot's picker) and the product's MenuGroup::MachineModule items. More
    // has the section as one submenu of this name ("Solid State Module").
    // For a product whose models have one module slot.
    std::string moduleMenu;
    // The pin-outs of the places whose control the paper panel shows, at the
    // left of its header, instead of the bar: Calc-U-59's PC-100C over its
    // paper.
    std::set<std::string> pinOutsOnPaper;
    // The media kinds a mobile bar keeps ("magnetic-card"); every other
    // medium is chosen through More there.
    std::set<std::string> mobileBarMedia;
    // Name & Save… of a media place, which the shell carries out with the
    // media components' dialog: from the place's submenu (mobile), from the
    // button after each module slot's picker on the bar (`slotButtons`) and
    // from a product's own media control (the frontend shell's
    // nameAndSave(place)). The dialog asks for the name with the place's
    // prompt in `prompts` (by the place of the topic `media`), else with `prompt`.
    struct NameAndSave {
        bool slotButtons = false;
        std::string prompt = "Name:";
        std::map<std::string, std::string> prompts;   // place → prompt ("floppy" → "Disk name:")
    };
    NameAndSave nameAndSave;
    // A product with a program loader (LibraryPartsSetup::programLoader):
    // the suffixes its program files have (".bas"), for Load Program…'s
    // filter and the Web's accept list. Set, File has Load Program…
    // (MenuModel), which every frontend carries out with the library's
    // program flows.
    std::optional<std::vector<std::string>> programSuffixes;
    std::vector<ProductItem> items;
};

// Load Program…'s file dialog filter: "Programs (*.bas *.bbin *.wav
// *.bin);;All Files (*)". Empty without a program loader.
std::string programFileFilter(const ShellProduct&);

// The Name & Save dialog's prompt for a place.
std::string nameAndSavePrompt(const ShellProduct&, const std::string& place);
// The label before a media place's control: mediaPlaceLabels, else none
// (the bar's Media control carries it).
std::string mediaPlaceLabel(const ShellProduct&, const std::string& place);

// The About dialog: the product's name, "Version <v> (<build>)",
// its texts and links in order, then its sections, each a heading over
// "Label: value" rows: "Support Information" ("Package" and "Built" from
// the product, then the host's rows such as Page, Browser, OS, Hardware)
// and "Display" (displayRows); a section without a row is left out. The
// buttons are Copy and OK.
using SupportRows = std::vector<std::pair<std::string, std::string>>;   // label, value
struct AboutSection {
    std::string heading;
    SupportRows rows;
};
struct AboutModel {
    std::string title;     // "About <name>"
    std::string name;
    std::string version;   // "Version 1.2.3 (abc123)"
    std::vector<std::string> lines;
    std::vector<std::pair<std::string, std::string>> links;
    std::vector<AboutSection> sections;
};

// What the frontend measures of the screen its window is on, when About
// opens. Reported and the window are in the system's own units (points,
// logical or CSS pixels); `scale` is pixels per such unit; `panel` the
// screen's native mode in pixels, where the system tells it (macOS, whose
// "looks like" modes draw more pixels than the panel has). Zero, empty:
// not known.
struct DisplaySize {
    int width = 0, height = 0;
};
struct DisplayFacts {
    std::string windowing;   // Linux: "Wayland", "X11", "X11 on Wayland"
    std::string screen;      // the screen's name
    DisplaySize reported;
    double scale = 0;
    DisplaySize panel;
    DisplaySize window;
};
// One row per fact known: Windowing, Screen, Reported, Scale, Actual (the
// pixels drawn: Reported × Scale), Panel (only where it differs from
// Actual), Window; sizes as "2560 × 1440", the scale as "2" or "1.25".
SupportRows displayRows(const DisplayFacts&);

// The product's models (its settings declaration's) in Load Preset…'s
// filter, in the Web's uploads, before `alsoUploads` (the files a preset can
// name: ".bas,.yaml"), and on the bar by their short name, the ID after its
// dash (Model-B2 → B2).
void setModels(ShellProduct& p, const std::vector<std::string>& models, const std::string& alsoUploads);

// `host`: what the frontend knows of where it runs; a row with an empty
// value is left out. `display`: the Display section's facts.
AboutModel about(const ShellProduct&, const SupportRows& host = {}, const DisplayFacts& display = {});
// What Copy puts on the clipboard: the visible texts as plain text, one per
// line, without the links (they name only places to go), and each section
// after a blank line: its heading, then its rows as "Label: value".
std::string aboutText(const AboutModel&);

// The state topics the product's items follow (checkedBy, childrenFrom), each once:
// a frontend keeps their last values in ShellInputs::productTopics.
std::vector<sessions::TopicName> productTopics(const ShellProduct&);
// An entry in `in.productTopics` for each of them, Null until its state
// comes; takeState keeps the topics that have one.
void followProductTopics(ShellInputs& in, const ShellProduct&);

// The problems of a product's shell data, for its tests: a model or
// peripheral with variants in `catalogueControlState` and no label, an empty
// name, duplicate item ids, an item that follows a topic and
// sends no command, an item's `mediaPlace` that the
// control state does not list (pass each model's control state). Empty when
// sound.
std::vector<std::string> checkShellProduct(const ShellProduct&, const sessions::Value& catalogueControlState);
// The same over every model's control state, and an item's `mediaPlace`
// that none of them lists.
std::vector<std::string> checkShellProduct(const ShellProduct&, const std::vector<sessions::Value>& controlStates);

} // namespace calcu::shell
