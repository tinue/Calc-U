#include "shell/SettingsModel.hpp"
#include "files/FileCache.hpp"
#include "settings/Paths.hpp"
#include "settings/Startup.hpp"
#include "settings/WindowPlace.hpp"
#include "shell/Inputs.hpp"
#include <algorithm>
#include <iterator>
#include <optional>
#include <utility>

namespace calcu::shell {

namespace {

using sessions::Value;
using Widget = DialogRow::Widget;

bool wanted(const std::vector<std::string>& keysShown, const settings::KeyDecl& d) {
    return keysShown.empty() ||
           std::find(keysShown.begin(), keysShown.end(), d.section + "." + d.key) != keysShown.end();
}

// The dialog's sections, in order, by the declared section; a key of
// another section has no row.
struct SectionTitle {
    const char* section;
    const char* title;
};
constexpr SectionTitle kSections[] = {{"startup", "General"}, {"sound", "Sound"},   {"preset", "Startup presets"},
                                      {"storage", "Storage"},  {"folders", "Folders"}, {"trace", "Tracing"},
                                      {"app-log", kAppLogSection}};

// The row's widget, by what the key holds.
std::optional<Widget> widgetOf(const settings::KeyDecl& d) {
    using K = settings::ValueKind;
    if (d.kind == K::ModelOrLast) return Widget::StartupModel;
    if (d.section == "preset") return Widget::StartupPreset;
    if (d.section == "folders" || d.kind == K::Path) return Widget::Folder;   // [folders] keeps "fixed:<folder>" as text
    if (d.kind == K::Integer) return d.slider ? Widget::Slider : Widget::Integer;
    if (d.kind == K::Choice) return Widget::Choice;
    return std::nullopt;
}

const Value* rowOf(const Value& settings, const std::string& section, const std::string& key) {
    for (const auto& r : read::elements(settings, "rows"))
        if (read::text(r, "section") == section && read::text(r, "key") == key) return &r;
    return nullptr;
}

} // namespace

std::vector<std::string> presetKeys(const settings::ProductDecl& decl) {
    std::vector<std::string> out;
    for (const std::string& m : decl.models) out.push_back("preset." + m);
    return out;
}

DialogRow settingRow(const settings::ProductDecl& decl, const std::string& section, const std::string& key,
                     std::string label) {
    DialogRow row{Widget::Text, section, key, std::move(label)};
    const settings::KeyDecl* d = decl.find(section, key);
    if (!d) return row;
    row.widget = d->kind == settings::ValueKind::Boolean ? Widget::Checkbox : widgetOf(*d).value_or(Widget::Text);
    if (row.label.empty()) row.label = d->label;
    for (std::size_t c = 0; c < d->choiceLabels.size() && c < d->choices.size(); ++c)
        row.choices.push_back({d->choices[c], d->choiceLabels[c]});
    if (d->kind == settings::ValueKind::ModelOrLast && !decl.modelGroups.empty()) {   // a group by its first model
        row.choices = {{"last", "Last used"}};
        for (const auto& g : decl.modelGroups) row.choices.emplace_back(g.front(), settings::groupLabel(g));
    }
    return row;
}

DialogSection debugServerBox() {
    DialogRow on{Widget::Checkbox, "debug", "dap-enabled", "Debug server"};
    on.beside = "Let VS Code connect";
    DialogRow status{Widget::Status, "debug", "status", "Status"};
    status.action = "Disconnect";
    status.command = commands::kDapDisconnect;
    return {"Debug server for VS Code", {on, {Widget::Integer, "debug", "dap-port", "Port"}, status}, "debug"};
}

DialogSpec familySections(const settings::ProductDecl& decl, const std::vector<std::string>& keysShown) {
    std::vector<DialogSection> sections;
    for (const auto& s : kSections) sections.push_back({s.title, {}});
    for (const auto& d : decl.keys) {
        if (d.label.empty() || !wanted(keysShown, d)) continue;
        const auto widget = widgetOf(d);
        std::size_t i = 0;
        while (i < std::size(kSections) && d.section != kSections[i].section) ++i;
        if (!widget || i == std::size(kSections)) continue;
        sections[i].rows.push_back(settingRow(decl, d.section, d.key));
    }
    DialogSpec spec;
    for (auto& s : sections)
        if (!s.rows.empty()) spec.sections.push_back(std::move(s));
    return spec;
}

namespace {

// A row as `settings` has it now; nullopt: it has no such key.
std::optional<ShownRow> shownRow(const Value& settings, const Value& presetList, const DialogRow& row, bool onPage) {
    const std::string home = read::text(settings, "home");
    const bool noSetting = row.widget == Widget::Note || row.widget == Widget::FolderList || row.widget == Widget::Status;
    const Value* r = noSetting ? nullptr : rowOf(settings, row.section, row.key);
    if (!r && !noSetting) return std::nullopt;
    ShownRow s;
    s.row = row;
    if (r) {
        s.value = read::text(*r, "value");
        s.shown = s.value;
        s.resettable = !read::flag(*r, "isDefault", true);
        if (const Value* m = r->find("min"); m && m->integer()) s.min = *m->integer();
        if (const Value* m = r->find("max"); m && m->integer()) s.max = *m->integer();
    }
    switch (row.widget) {
    case Widget::StartupModel:
        if (!row.choices.empty()) {
            s.choices = row.choices;
            break;
        }
        for (const auto& c : read::elements(*r, "choices"))
            if (c.string()) s.choices.emplace_back(*c.string(), *c.string() == "last" ? "Last used" : *c.string());
        break;
    case Widget::StartupPreset: {
        s.choices.emplace_back("", "None");
        bool listed = s.value.empty();
        const auto& entries = read::elements(presetList, "entries");
        for (const auto& e : entries) {
            if (read::text(e, "kind") != "startup") continue;
            bool forRow = false;
            for (const auto& m : read::elements(e, "models")) forRow = forRow || (m.string() && *m.string() == row.key);
            if (!forRow) continue;
            const std::string ref = read::text(e, "bundlePath");
            // The name alone: the row is narrow (a phone's), and a label
            // that wraps grows the row.
            s.choices.emplace_back(ref, read::text(e, "name"));
            listed = listed || ref == s.value;
        }
        s.chooseLabel = kChooseLabel;
        if (listed) break;
        const bool cached = files::liesIn(s.value, read::text(presetList, "cacheFolder"));   // the Web's
        const std::string path = settings::withTilde(s.value, home);
        if (!onPage) {
            s.choices.emplace_back(s.value, cached ? files::plainFileName(s.value) : path);
            break;
        }
        // A bundled one that is not in the list (once that is here) is gone.
        s.problem = read::flag(*r, "missing", false) || (!entries.empty() && settings::isBundled(s.value));
        s.choices.emplace_back(s.value, (s.problem ? "Missing: " : "") + files::plainFileName(s.value));
        if (!cached) s.tip = path;
        break;
    }
    case Widget::SaveFolder:
        s.tip = read::text(*r, "problem");
        s.problem = !s.tip.empty();
        s.shown = settings::withTilde(read::text(*r, "inUse"), home);
        break;
    case Widget::FolderList:
        s.choices = row.choices;
        break;
    case Widget::Folder:
    case Widget::StartFolder:
        s.shown = settings::withTilde(read::text(*r, "inUse"), home);
        break;
    case Widget::Choice: {
        if (!row.choices.empty()) {   // exactly these; a value not among them as written
            s.choices = row.choices;
            bool listed = false;
            for (const auto& c : row.choices) listed = listed || c.first == s.value;
            if (!listed) s.choices.emplace_back(s.value, s.value);
            break;
        }
        // The choice an empty value stands for is that empty value.
        const std::string emptyMeans = read::text(*r, "emptyMeans");
        for (const auto& c : read::elements(*r, "choices")) {
            if (!c.string() || (!emptyMeans.empty() && c.string()->empty())) continue;
            s.choices.emplace_back(*c.string() == emptyMeans ? std::string() : *c.string(), *c.string());
        }
        break;
    }
    case Widget::Slider:   // always with its bounds: a declaration without them is 0..100
        s.min = s.min.value_or(0);
        s.max = s.max.value_or(100);
        break;
    case Widget::Checkbox:
    case Widget::Integer:
    case Widget::Text:
    case Widget::Note:
    case Widget::Status:
        break;
    }
    return s;
}

std::vector<ShownSection> shownSections(const Value& settings, const Value& presetList, const std::vector<DialogSection>& sections,
                                        bool onPage) {
    std::vector<ShownSection> out;
    for (const auto& section : sections) {
        ShownSection shown{section.title, {}, section.id};
        for (const auto& row : section.rows)
            if (auto s = shownRow(settings, presetList, row, onPage)) shown.rows.push_back(std::move(*s));
        if (!shown.rows.empty()) out.push_back(std::move(shown));
    }
    return out;
}

// The default's name in the reset's tooltip.
std::string defaultNameOf(const ShownRow& r, const Value& settings) {
    if (!r.row.defaultName.empty()) return r.row.defaultName;
    if (r.row.widget == Widget::StartFolder) return "the folder used last";
    const Value* setting = rowOf(settings, r.row.section, r.row.key);
    const std::string def = setting ? read::text(*setting, "default") : std::string();
    if (r.row.widget == Widget::Checkbox) return def == "true" ? "on" : "off";
    for (const auto& [value, label] : r.choices)
        if (value == def) return label;
    return def.empty() ? "the default" : def;
}

// What a row on a page has beyond one of the dialog.
void completeForPage(ShownRow& r, std::string name, const ShellInputs& in) {
    r.name = std::move(name);
    r.hint = r.row.hint;
    r.beside = r.row.beside;
    if (r.row.widget == Widget::SaveFolder) r.hint = r.problem ? kFolderNotUsable : kFolderNotMoved;
    if (r.row.widget == Widget::Integer && r.beside.empty() && r.min && r.max)
        r.beside = std::to_string(*r.min) + " to " + std::to_string(*r.max);
    if (r.row.widget == Widget::StartupModel) {
        const Value* setting = rowOf(in.settings, r.row.section, r.row.key);
        const std::string model = setting ? read::text(*setting, "inUse") : std::string();
        // A group with a choice has a [default-model].
        r.hint = r.value == "last"                              ? "Starts the model that ran last: now the " + model + "."
                 : rowOf(in.settings, "default-model", r.value) ? "Starts the " + model + ", the default model of its group."
                                                                : "Starts the " + model + ".";
    }
    r.resetTip = "Reset to " + defaultNameOf(r, in.settings);
    const auto state = in.settingStates.find(r.row.id());
    if (state != in.settingStates.end()) r.state = state->second;
}

// A row of the table of models. The ROM belongs to the default model.
ShownGroup shownGroup(const std::vector<std::string>& models, const ShellInputs& in) {
    ShownGroup out{models.front(), settings::groupLabel(models), {}};
    auto cell = [&](Widget widget, const char* section, const std::string& key, const std::string& name) {
        ShownCell c;
        c.row = shownRow(in.settings, in.presetList, {widget, section, key, name}, true);
        if (c.row) completeForPage(*c.row, name, in);
        return c;
    };
    ShownCell byDefault = cell(Widget::Choice, "default-model", models.front(), "Default model of " + out.label);
    const Value* setting = rowOf(in.settings, "default-model", models.front());
    const std::string model = setting ? read::text(*setting, "inUse") : models.back();
    if (!byDefault.row) byDefault.text = model;
    out.cells.push_back(std::move(byDefault));

    ShownCell rom = cell(Widget::Choice, "rom", model, "ROM of " + model);
    if (!rom.row) {
        rom.text = "One ROM";
        for (const auto& m : models) {
            if (!rowOf(in.settings, "rom", m)) continue;
            ShownRow off;   // another model of the group has a choice: the control stays where it is
            off.row = {Widget::Choice, "rom", model, "ROM of " + model};
            off.name = off.row.label;
            off.choices = {{"", rom.text}};
            off.state.enabled = false;
            off.state.reason = "The " + model + " has one ROM";
            rom.row = std::move(off);
            break;
        }
    }
    out.cells.push_back(std::move(rom));
    out.cells.push_back(cell(Widget::StartupPreset, "preset", models.front(), "Startup preset of " + out.label));
    return out;
}

} // namespace

DialogSection saveFolderBox(const settings::ProductDecl& decl, std::string title) {
    DialogRow folder{Widget::SaveFolder, "storage", "save-folder", title};
    folder.defaultName = "~/" + decl.productName;   // Paths::saveFolder()
    DialogRow list{Widget::FolderList, "storage", "folders", "Everything the emulator writes goes in here, one folder for each kind of file:"};
    for (const auto& f : decl.folders) list.choices.emplace_back(f.name, f.holds);
    return {std::move(title), {std::move(folder), std::move(list)}, "save-folder"};
}

const char* openFolderLabel(settings::HostOs os) {
    switch (os) {
    case settings::HostOs::MacOS: return "Open in Finder";
    case settings::HostOs::Windows: return "Open in Explorer";
    default: return "Open folder";
    }
}

ShownSettings settingsWindow(const ShellInputs& in, const DialogSpec& spec) {
    ShownSettings out;
    if (spec.pages.empty()) return out;
    const Value* window = in.settings.find("window");
    const std::string last = window ? read::text(*window, settings::kSettingsSectionKey) : std::string();
    for (const auto& p : spec.pages) {
        ShownPage page{p.id, p.title, p.summary, p.hint, shownSections(in.settings, in.presetList, p.sections, true), p.intro, p.introNarrow};
        for (auto& s : page.sections)
            for (auto& r : s.rows) completeForPage(r, r.row.label + ", " + s.title, in);
        for (const auto& models : p.modelGroups) page.groups.push_back(shownGroup(models, in));
        if (p.id == last) out.page = last;
        out.pages.push_back(std::move(page));
    }
    if (out.page.empty()) out.page = out.pages.front().id;
    out.problem = read::text(in.settings, "notSaved");
    out.message = out.problem.empty() ? kChangesApply : kChangesNotSaved;
    if (!out.problem.empty()) return out;
    for (const auto& p : out.pages)   // the first in the message, each of them in the details
        for (const auto& g : p.groups)
            for (const auto& c : g.cells) {
                if (!c.row || !c.row->problem) continue;
                if (out.problem.empty())
                    out.message = g.label + ": preset " + files::plainFileName(c.row->value) + " not found. It starts without a preset.";
                out.problem += (out.problem.empty() ? "" : "\n") + g.label + ": " + (c.row->tip.empty() ? c.row->value : c.row->tip);
            }
    return out;
}

std::vector<ShownSection> dialog(const Value& settings, const Value& presetList, const DialogSpec& spec) {
    std::vector<ShownSection> out = shownSections(settings, presetList, spec.sections, false);
    const auto appLog = std::find_if(out.begin(), out.end(), [](const ShownSection& s) { return s.title == kAppLogSection; });
    if (appLog != out.end()) std::rotate(appLog, appLog + 1, out.end());
    return out;
}

} // namespace calcu::shell
