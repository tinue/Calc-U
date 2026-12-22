#pragma once
#include "sessions/Value.hpp"
#include "settings/Declaration.hpp"
#include "settings/PlatformBase.hpp"
#include "shell/Inputs.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// The Settings of a product: a dialog of one column of sections (dialog()), or,
// for a product that declares pages, a window with a list of them
// (settingsWindow()). Its sections and rows: what the frontend shows, in order;
// the values come from the `settings` topic (SettingsPart), the startup
// presets from the `preset-list` reply. The family rows' labels are fixed
// here; the product labels its own.

namespace calcu::shell {

struct DialogRow {
    enum class Widget {
        StartupModel, StartupPreset, Folder, Integer, Slider, Choice, Text, Note,
        // On pages only: a checkbox; where a file dialog starts ([folders]
        // <kind>); a state the host gives (ShellInputs::settingStates) with a button.
        // SaveFolder: its folder, alone in its box, with a button that opens it;
        // FolderList: a line, then the names of folders with a few words each.
        Checkbox, StartFolder, Status, SaveFolder, FolderList
    };
    Widget widget = Widget::Text;
    std::string section, key, label;
    // Choice: the values offered, with their labels, in order; empty:
    // every declared value as written. FolderList: the names, with their words.
    std::vector<std::pair<std::string, std::string>> choices = {};
    // On pages only.
    std::string hint = {};          // a line below the control; StartFolder: the menu entry
    std::string beside = {};        // Checkbox: its words; Integer: its unit, else its range is shown
    std::string defaultName = {};   // the default in the reset's tooltip; empty: as the row shows it
    std::string action = {};        // Status: its button's label
    sessions::CommandName command = {};   // what the button sends; empty: it copies the state's `copy`
};
struct DialogSection {
    std::string title;
    std::vector<DialogRow> rows;
    std::string id = {};   // on pages: the box's object name, settings-box-<id>
};
struct DialogPage {
    std::string id, title;
    std::string summary;   // below the title in the list of pages
    std::string hint;      // beside the title on the page
    std::vector<DialogSection> sections;
    // In place of sections a table: a row per model group
    // (settings::ProductDecl::modelGroups), a paragraph above it; another
    // one where a narrow window shows boxes.
    std::string intro = {}, introNarrow = {};
    std::vector<std::vector<std::string>> modelGroups = {};
};
struct DialogSpec {   // the frontend's, in order
    std::vector<DialogSection> sections;
    std::vector<DialogPage> pages = {};   // any: a window with pages in place of the dialog
};

// General, Sound, Startup presets, Storage, Folders, Tracing, App log for the family
// keys the declaration has and this frontend shows ("section.key"; empty:
// every family key it declares). The product appends its own sections.
DialogSpec familySections(const settings::ProductDecl&, const std::vector<std::string>& keysShown = {});
// The row of a declared key, its widget by what the key holds; `label`
// empty: the declaration's.
DialogRow settingRow(const settings::ProductDecl&, const std::string& section, const std::string& key,
                     std::string label = {});
// The debug server's box on a page; its Status row is "debug.status".
DialogSection debugServerBox();
// Debugger: the DAP server's [debug] keys, for a product with one (a
// desktop frontend's; the Web has no server).
DialogSection debuggerSection();
// The startup preset's key of each model of the declaration ("preset.Model-A"),
// in its order: for `keysShown`.
std::vector<std::string> presetKeys(const settings::ProductDecl&);

// The SaveFolder row's box: what the product's folders in it hold.
DialogSection saveFolderBox(const settings::ProductDecl&, std::string title, std::string defaultName);
// What opens a folder in the platform's file manager: "Open in Finder".
const char* openFolderLabel(settings::HostOs);

struct ShownRow {   // what a widget shows
    DialogRow row;
    std::string value;   // the setting's value
    std::string shown;   // a folder in use with `~` for home; else the value
    std::vector<std::pair<std::string, std::string>> choices;   // value, label
    // StartupPreset: the label of the last entry, which is no value but
    // opens the platform's file chooser (then choose-startup-preset).
    std::string chooseLabel;
    bool resettable = false;   // differs from its default
    std::optional<std::int64_t> min, max;   // as declared; a Slider always has both
    // On pages only.
    std::string name;       // for screen readers, with its box: "Volume, Sound"
    std::string hint;       // the line below the control
    std::string beside;     // after the control: a checkbox's words, a unit, a range
    std::string resetTip;   // "Reset to PC-1500A"
    std::string tip;        // the control's tooltip: a chosen file's whole path
    bool problem = false;   // shown in the problem colour: a file that is missing, a folder that cannot be used
    SettingState state;     // the host's; a row without one: enabled
};
struct ShownSection {
    std::string title;
    std::vector<ShownRow> rows;
    std::string id = {};
};
// A cell of the table of models: a control, or text where there is never a choice.
struct ShownCell {
    std::string text;
    std::optional<ShownRow> row;
};
struct ShownGroup {
    std::string id, label;            // its first model; "PC-1500 / 1500A"
    std::vector<ShownCell> cells;     // of the columns after the first
};
struct ShownPage {
    std::string id, title, summary, hint;
    std::vector<ShownSection> sections;
    std::string intro = {}, introNarrow = {};
    std::vector<ShownGroup> groups = {};   // any: the table of models in place of sections
};
// The table's columns. In a narrow window each group is a box, its cells the
// rows, with these short labels; one without a control is left out there.
struct ModelColumn {
    const char* title;
    const char* shortLabel;
    int percent;   // of the table's width
};
inline constexpr ModelColumn kModelColumns[] = {
    {"Models", "", 25}, {"Default model", "Default", 23}, {"ROM", "ROM", 21}, {"Startup preset", "Preset", 31}};
struct ShownSettings {
    std::vector<ShownPage> pages;   // empty: the product has the dialog
    std::string page;               // the one shown last ([window] settings-section), else the first
    std::string message;            // at the foot of every page
    std::string problem;            // the message is one: the details
};

inline constexpr const char* kSettingsTitle = "Settings";
inline constexpr const char* kChangesApply = "Changes apply at once and are saved.";
inline constexpr const char* kChangesNotSaved = "Changes last until you quit: they cannot be saved.";
inline constexpr const char* kResetLegend = "Changed by you. Click to go back to the default.";
inline constexpr const char* kFolderNotMoved = "Changing the folder does not move the files that are already in the old one.";
inline constexpr const char* kFolderNotUsable =
    "Cannot write to this folder, so nothing is saved. Connect the disk or choose another folder.";
inline constexpr const char* kChooseLabel = "Choose…";
inline constexpr const char* kAppLogSection = "App log";

// The sections with the rows the `settings` topic has, in the spec's order
// but the App log section, which every dialog ends with (behind the
// sections a product appends); a section without a row is left out.
std::vector<ShownSection> dialog(const sessions::Value& settings, const sessions::Value& presetList, const DialogSpec&);
// The window of a product with pages, from the shell's inputs; the pages'
// sections in the spec's order.
ShownSettings settingsWindow(const ShellInputs&, const DialogSpec&);

} // namespace calcu::shell
