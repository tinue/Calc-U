#include "shell/SettingsModel.hpp"
#include "files/FileCache.hpp"
#include "settings/Paths.hpp"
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

DialogSection debuggerSection() {
    using W = DialogRow::Widget;
    return {"Debugger", {{W::Choice, "debug", "dap-enabled", "Debug server (DAP)"}, {W::Integer, "debug", "dap-port", "Port"}}};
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

std::vector<ShownSection> shownSections(const Value& settings, const Value& presetList, const std::vector<DialogSection>& sections) {
    std::vector<ShownSection> out;
    const std::string home = read::text(settings, "home");
    for (const auto& section : sections) {
        ShownSection shown{section.title, {}, section.id};
        for (const auto& row : section.rows) {
            const bool noSetting = row.widget == Widget::Note || row.widget == Widget::Status;
            const Value* r = noSetting ? nullptr : rowOf(settings, row.section, row.key);
            if (!r && !noSetting) continue;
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
                for (const auto& c : read::elements(*r, "choices"))
                    if (c.string()) s.choices.emplace_back(*c.string(), *c.string() == "last" ? "Last used" : *c.string());
                break;
            case Widget::StartupPreset: {
                s.choices.emplace_back("", "None");
                bool listed = s.value.empty();
                for (const auto& e : read::elements(presetList, "entries")) {
                    if (read::text(e, "kind") != "startup" || read::text(e, "model") != row.key) continue;
                    const std::string ref = read::text(e, "bundlePath");
                    // The name alone: the row is narrow (a phone's), and a label
                    // that wraps grows the row.
                    s.choices.emplace_back(ref, read::text(e, "name"));
                    listed = listed || ref == s.value;
                }
                if (!listed) {   // a chosen file; one in the Web's file cache by its name
                    const std::string cache = read::text(presetList, "cacheFolder");
                    s.choices.emplace_back(s.value, files::liesIn(s.value, cache) ? files::plainFileName(s.value)
                                                                                 : settings::withTilde(s.value, home));
                }
                s.chooseLabel = kChooseLabel;
                break;
            }
            case Widget::Folder:
            case Widget::StartFolder:
                s.shown = settings::withTilde(read::text(*r, "inUse"), home);
                break;
            case Widget::Choice:
                if (!row.choices.empty()) {   // exactly these; a value not among them as written
                    s.choices = row.choices;
                    bool listed = false;
                    for (const auto& c : row.choices) listed = listed || c.first == s.value;
                    if (!listed) s.choices.emplace_back(s.value, s.value);
                    break;
                }
                for (const auto& c : read::elements(*r, "choices"))
                    if (c.string()) s.choices.emplace_back(*c.string(), *c.string());
                break;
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
            shown.rows.push_back(std::move(s));
        }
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
void completeForPage(ShownRow& r, const std::string& box, const ShellInputs& in) {
    r.name = r.row.label + ", " + box;
    r.hint = r.row.hint;
    r.beside = r.row.beside;
    if (r.row.widget == Widget::Integer && r.beside.empty() && r.min && r.max)
        r.beside = std::to_string(*r.min) + " to " + std::to_string(*r.max);
    if (r.row.widget == Widget::StartupModel) {
        const Value* setting = rowOf(in.settings, r.row.section, r.row.key);
        const std::string model = setting ? read::text(*setting, "inUse") : std::string();
        r.hint = r.value == "last" ? "Starts the model that ran last: now the " + model + "." : "Starts the " + model + ".";
    }
    r.resetTip = "Reset to " + defaultNameOf(r, in.settings);
    const auto state = in.settingStates.find(r.row.section + "." + r.row.key);
    if (state != in.settingStates.end()) r.state = state->second;
}

} // namespace

ShownSettings settingsWindow(const ShellInputs& in, const DialogSpec& spec) {
    ShownSettings out;
    if (spec.pages.empty()) return out;
    const Value* window = in.settings.find("window");
    const std::string last = window ? read::text(*window, settings::kSettingsSectionKey) : std::string();
    for (const auto& p : spec.pages) {
        ShownPage page{p.id, p.title, p.summary, p.hint, shownSections(in.settings, in.presetList, p.sections)};
        for (auto& s : page.sections)
            for (auto& r : s.rows) completeForPage(r, s.title, in);
        if (p.id == last) out.page = last;
        out.pages.push_back(std::move(page));
    }
    if (out.page.empty()) out.page = out.pages.front().id;
    out.problem = read::text(in.settings, "notSaved");
    out.message = out.problem.empty() ? kChangesApply : kChangesNotSaved;
    return out;
}

std::vector<ShownSection> dialog(const Value& settings, const Value& presetList, const DialogSpec& spec) {
    std::vector<ShownSection> out = shownSections(settings, presetList, spec.sections);
    const auto appLog = std::find_if(out.begin(), out.end(), [](const ShownSection& s) { return s.title == kAppLogSection; });
    if (appLog != out.end()) std::rotate(appLog, appLog + 1, out.end());
    return out;
}

} // namespace calcu::shell
