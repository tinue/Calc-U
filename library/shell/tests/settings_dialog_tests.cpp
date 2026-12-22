// SettingsPart (the `settings` topic, `set-setting`) and the dialog model,
// on the settings area's
// test product declaration (library/settings/tests/TestProduct.hpp) and an
// app session in virtual time.
#include "../../settings/tests/TestProduct.hpp"
#include "TestFrontend.hpp"
#include "TestHarness.hpp"
#include "TestMachines.hpp"
#include "TestShellPart.hpp"
#include "sessions/AppSession.hpp"
#include "sessions/MachineSession.hpp"
#include "settings/OpenFolders.hpp"
#include "settings/WindowPlace.hpp"
#include "shell/SettingsModel.hpp"
#include "shell/SettingsPart.hpp"
#include <map>
#include <memory>
#include <optional>
#include <string>

using namespace calcu;
using namespace calcu::shell;
namespace st = calcu::shell::test;
namespace sett = calcu::settings;
using sessions::Value;

namespace {

sett::SettingsFile openFile(const sett::test::TempDir& home, bool writable, const sett::ProductDecl& decl) {
    const std::string path = home.str() + "/settings/Test-Product.ini";
    if (!writable) {
        std::filesystem::create_directories(home.str() + "/settings");
        sett::test::writeText(path, "[startup]\nmodel = Model-B\n");
    }
    return sett::SettingsFile::open(decl, path);
}

// A product's settings, its paths, a SettingsPart and a long operation in
// one session, a test frontend listening.
struct Rig {
    sett::test::TempDir home{"calcu-shell-home"};
    sett::SettingsFile file;
    std::unique_ptr<sett::Paths> paths;
    std::unique_ptr<SettingsPart> part;
    st::TestShellPart shellPart;
    std::unique_ptr<sessions::AppSession> session;
    sessions::test::TestFrontend fe;
    sessions::ListenerId id = 0;
    std::vector<std::string> changed;

    // Not writable: a file without a format version, which is left untouched
    // for the whole run.
    explicit Rig(bool writable = true, std::vector<std::string> alsoShown = {},
                 const sett::ProductDecl& decl = sett::test::testProduct())
        : file(openFile(home, writable, decl)) {
        sett::HostDirs dirs;
        dirs.home = home.str();
        dirs.settingsBase = home.str() + "/settings";
        paths = std::make_unique<sett::Paths>(file, dirs);
        SettingsPartSetup s;
        s.file = &file;
        s.paths = paths.get();
        s.changed = [this](std::string_view sec, std::string_view key) { changed.push_back(std::string(sec) + "." + std::string(key)); };
        s.alsoShown = std::move(alsoShown);
        part = std::make_unique<SettingsPart>(std::move(s));
        sessions::AppSessionSetup a;
        a.clock = [] { return pacing::WallTime{0}; };   // a clock that stands: nothing runs unless called
        a.hostTime = [] { return std::chrono::system_clock::time_point{}; };
        a.parts = {part.get(), &shellPart};
        a.hosting = sessions::Hosting::Paced;
        session = std::make_unique<sessions::AppSession>(std::move(a));
        session->machineSession().setMachine(machine::test::buildTestMachine(machine::test::kSeg), pacing::PacingProfile{}, 0);
        id = session->listen(fe);
    }
    sessions::CallId set(const char* section, const char* key, Value v) {
        return session->send(id, {commands::kSetSetting, Value::object({{"section", section}, {"key", key}, {"value", std::move(v)}})});
    }
    Value topic() const {
        const auto* p = fe.mirror.state(kSettingsTopic);
        return p ? (*p)->toValue() : Value();
    }
    const Value* row(const char* section, const char* key) const {
        static Value kept;
        kept = topic();
        for (const auto& r : read::elements(kept, "rows"))
            if (read::text(r, "section") == section && read::text(r, "key") == key) return &r;
        return nullptr;
    }
    std::string rowText(const char* section, const char* key, const char* field) const {
        const Value* r = row(section, key);
        return r ? read::text(*r, field) : std::string("<none>");
    }
};

std::vector<ShownSection> shown(const Rig& r, const std::vector<std::string>& keys = {}) {
    return dialog(r.topic(), st::presetList(), familySections(sett::test::testProduct(), keys));
}

// A copy: the sections are often a temporary.
std::optional<ShownRow> find(const std::vector<ShownSection>& ss, const std::string& key) {
    for (const auto& s : ss)
        for (const auto& r : s.rows)
            if (r.row.section + "." + r.row.key == key) return r;
    return std::nullopt;
}

bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string titles(const std::vector<ShownSection>& ss) {
    std::string t;
    for (const auto& s : ss) t += (t.empty() ? "" : "|") + s.title;
    return t;
}

} // namespace

TEST(settings_sections_shown_for_keys_present) {
    Rig r;
    CHECK_EQ(std::string(kSettingsTitle), std::string("Settings"));
    const auto all = shown(r);
    CHECK_EQ(titles(all), std::string("General|Startup presets|Storage|Folders|Tracing"));
    CHECK_EQ(std::string(find(all, "startup.model")->row.label), std::string("Startup model"));
    CHECK_EQ(std::string(find(all, "storage.save-folder")->row.label), std::string("Save folder"));
    CHECK_EQ(std::string(find(all, "trace.folder")->row.label), std::string("Trace folder"));
    CHECK_EQ(std::string(find(all, "trace.max-file-size-mb")->row.label), std::string("Maximum file size (MB)"));
    CHECK_EQ(std::string(find(all, "folders.presets")->row.label), std::string("Presets folder"));
    CHECK(!find(all, "window.width"));           // never in the dialog
    CHECK(!find(all, "startup.last-model"));
    CHECK(r.row("window", "width") == nullptr);
    // A frontend with fewer keys (the Web: no folders) shows fewer sections.
    const auto web = shown(r, {"startup.model", "preset.Model-A", "preset.Model-B", "trace.max-file-size-mb"});
    CHECK_EQ(titles(web), std::string("General|Startup presets|Tracing"));
    // Startup model offers "Last used" and the product's models.
    auto sm = find(all, "startup.model");
    CHECK_EQ(sm->choices.size(), std::size_t{3});
    CHECK_EQ(sm->choices[0].second, std::string("Last used"));
    CHECK_EQ(sm->choices[1].first, std::string("Model-A"));
    // A product's own section follows the family's.
    auto spec = familySections(sett::test::testProduct());
    spec.sections.push_back(DialogSection{"Display", {{DialogRow::Widget::Choice, "test", "style", "Style"}}});
    const auto withProduct = dialog(r.topic(), st::presetList(), spec);
    CHECK_EQ(withProduct.back().title, std::string("Display"));
    CHECK_EQ(withProduct.back().rows[0].choices.size(), std::size_t{2});
}

// A frontend that shows a [window] key (Calc-U-59's
// Swift frontend on iOS) names it; it is then in the topic and set like any
// other; the rest of [window] stays out.
TEST(also_shown_key_in_topic_and_set) {
    Rig plain;
    CHECK(plain.row("window", "width") == nullptr);
    CHECK(!plain.fe.reply(plain.set("window", "width", "1000"))->done);
    Rig r(true, {"window.width"});
    CHECK(r.row("window", "width") != nullptr);
    const auto call = r.set("window", "width", "1000");
    CHECK(r.fe.reply(call) && r.fe.reply(call)->done);
    CHECK_EQ(r.file.integer("window", "width"), 1000L);
    CHECK_EQ(r.rowText("window", "width", "value"), std::string("1000"));
}

TEST(settings_change_written_at_once) {
    Rig r;
    const auto call = r.set("startup", "model", "Model-A");
    CHECK(r.fe.reply(call) && r.fe.reply(call)->done);
    // Written through at once, nothing waits for Close.
    CHECK(sett::test::readText(r.file.path()).find("model = Model-A") != std::string::npos);
    CHECK_EQ(r.rowText("startup", "model", "value"), std::string("Model-A"));
    CHECK_EQ(r.changed.size(), std::size_t{1});
    CHECK_EQ(r.changed[0], std::string("startup.model"));
    // A value the key does not accept is refused with the reason.
    const auto bad = r.set("trace", "max-file-size-mb", "nonsense");
    CHECK(r.fe.reply(bad) && !r.fe.reply(bad)->done);
    CHECK(r.fe.reply(bad)->reason.find("max-file-size-mb") != std::string::npos);
    // A page's whole numbers arrive as integers.
    const auto n = r.set("trace", "max-file-size-mb", Value(20));
    CHECK(r.fe.reply(n)->done);
    CHECK_EQ(r.file.integer("trace", "max-file-size-mb"), 20L);
    // A change from elsewhere shows at once.
    r.file.set("startup", "model", "Model-B");
    r.session->call(pacing::WallTime{0});
    CHECK_EQ(r.rowText("startup", "model", "value"), std::string("Model-B"));
}

TEST(startup_preset_choices) {
    Rig r;
    auto a = find(shown(r), "preset.Model-A");
    std::string labels;
    // The name alone, without the description ("The A start").
    for (const auto& [v, l] : a->choices) labels += v + "=" + l + ";";
    CHECK_EQ(labels, std::string("=None;examples:startup/a.test=Start A;examples:startup/a2.test=Start A2;"));
    CHECK_EQ(a->row.label, std::string("Model-A"));
    const auto call = r.set("preset", "Model-A", "examples:startup/a2.test");
    CHECK(r.fe.reply(call)->done);
    CHECK_EQ(std::string(find(shown(r), "preset.Model-A")->value), std::string("examples:startup/a2.test"));
    CHECK_EQ(find(shown(r), "preset.Model-A")->choices.size(), std::size_t{3});   // one of them: not added again
    CHECK_EQ(a->chooseLabel, std::string("Choose…"));   // last, no value: the file chooser
    // A chosen file is added as it is set.
    r.set("preset", "Model-B", r.home.str() + "/mine.test");
    auto b = find(shown(r), "preset.Model-B");
    CHECK_EQ(b->choices.back().first, r.home.str() + "/mine.test");
    CHECK_EQ(b->choices.back().second, std::string("~/mine.test"));
    // One in the Web's file cache by its name alone.
    r.set("preset", "Model-B", "/persist/cache/own.test");
    const Value list = Value::object({{"entries", *st::presetList().find("entries")}, {"cacheFolder", "/persist/cache"}});
    const auto cached = find(dialog(r.topic(), list, familySections(sett::test::testProduct())), "preset.Model-B");
    CHECK_EQ(cached->choices.back().second, std::string("own.test"));
}

TEST(folder_row_home_change_reset) {
    Rig r;
    auto save = find(shown(r), "storage.save-folder");
    CHECK_EQ(save->shown, std::string("~/Test-Product"));   // the default in use, with ~ for home
    CHECK(!save->resettable);
    r.set("storage", "save-folder", r.home.str() + "/Elsewhere");
    save = find(shown(r), "storage.save-folder");
    CHECK_EQ(save->shown, std::string("~/Elsewhere"));
    CHECK(save->resettable);   // "Reset" only while it differs
    r.set("storage", "save-folder", r.home.str() + "y/a");   // a name that only starts like home: as written
    CHECK_EQ(std::string(find(shown(r), "storage.save-folder")->shown), r.home.str() + "y/a");
    const auto reset = r.set("storage", "save-folder", Value());   // Reset: null is the default
    CHECK(r.fe.reply(reset)->done);
    save = find(shown(r), "storage.save-folder");
    CHECK_EQ(save->shown, std::string("~/Test-Product"));
    CHECK(!save->resettable);
    // A [folders] row: the folder a dialog starts in; Change… fixes it.
    CHECK_EQ(std::string(find(shown(r), "folders.presets")->shown), std::string("~"));
    r.set("folders", "presets", r.home.str() + "/presets");
    CHECK(sett::hasFixedOpenFolder(r.file, "presets"));
    CHECK_EQ(std::string(find(shown(r), "folders.presets")->shown), std::string("~/presets"));
    CHECK(find(shown(r), "folders.presets")->resettable);
    r.set("folders", "presets", Value());
    CHECK(!sett::hasFixedOpenFolder(r.file, "presets"));
    // remember-folder: a pick remembers the folder last used.
    r.session->send(r.id, {commands::kRememberFolder, Value::object({{"kind", "listings"}, {"folder", r.home.str() + "/p"}})});
    CHECK_EQ(std::string(find(shown(r), "folders.listings")->shown), std::string("~/p"));
    CHECK(!find(shown(r), "folders.listings")->resettable);
}

TEST(set_setting_while_operation_runs) {
    Rig r;
    r.session->send(r.id, {sessions::CommandName{"tsp.op"}, Value::object({{"ticks", 1'000'000}})});
    CHECK(r.session->busy());
    const auto call = r.set("startup", "model", "Model-B");
    CHECK(r.fe.reply(call) && r.fe.reply(call)->done);   // not held back
    CHECK(r.session->busy());   // and it starts nothing, stops nothing
    CHECK_EQ(r.rowText("startup", "model", "value"), std::string("Model-B"));
}

TEST(missing_startup_preset_still_shown) {
    Rig r;
    const std::string gone = r.home.str() + "/gone/start.test";
    r.set("preset", "Model-A", gone);
    auto a = find(shown(r), "preset.Model-A");
    CHECK_EQ(a->value, gone);
    CHECK_EQ(a->choices.back().first, gone);   // shown as set, though the file is not there
    CHECK_EQ(a->choices.back().second, std::string("~/gone/start.test"));
}

TEST(set_setting_unwritable_gives_notice) {
    Rig r(false);   // the file is not writable in this run
    const auto call = r.set("startup", "model", "Model-A");
    CHECK(r.fe.reply(call)->done);
    const auto notices = r.fe.noticeSentences();
    CHECK_EQ(notices.size(), std::size_t{1});
    CHECK(notices[0].find("not saved") != std::string::npos);
    CHECK_EQ(r.file.text("startup", "model"), std::string("Model-A"));   // kept for this run
    CHECK_EQ(r.rowText("startup", "model", "value"), std::string("Model-A"));
}

// A choice row with labels.
namespace {

DialogSpec styleSpec() {
    DialogSpec spec;
    DialogRow row{DialogRow::Widget::Choice, "test", "style", "Style"};
    row.choices = {{"one", "The first"}};   // "two" is declared and not offered
    spec.sections.push_back({"Look", {row}});
    return spec;
}

std::string choiceText(const ShownRow& r) {
    std::string s;
    for (const auto& [v, l] : r.choices) s += v + "=" + l + ";";
    return s;
}

} // namespace

TEST(choice_row_with_labels_offers_only_those) {
    Rig r;
    const auto ss = dialog(r.topic(), st::presetList(), styleSpec());
    const auto style = find(ss, "test.style");
    CHECK(style.has_value());
    CHECK_EQ(style->value, std::string("one"));
    CHECK_EQ(choiceText(*style), std::string("one=The first;"));
    // Without labels: every declared value as written.
    DialogSpec plain;
    plain.sections.push_back({"Look", {{DialogRow::Widget::Choice, "test", "style", "Style"}}});
    CHECK_EQ(choiceText(*find(dialog(r.topic(), st::presetList(), plain), "test.style")), std::string("one=one;two=two;"));
}

TEST(choice_value_not_listed_shown_as_written) {
    Rig r;
    CHECK(r.fe.reply(r.set("test", "style", "two"))->done);
    const auto style = find(dialog(r.topic(), st::presetList(), styleSpec()), "test.style");
    CHECK_EQ(style->value, std::string("two"));
    CHECK_EQ(choiceText(*style), std::string("one=The first;two=two;"));
}

// remember-window: a page's own windows write their [window] keys, which
// the topic carries (no dialog rows); a key not declared or a value it
// does not take refuses them all.
TEST(remember_window_writes_declared_window_keys) {
    Rig r;
    CHECK(r.row("window", "paper-own-window") == nullptr);
    CHECK_EQ(read::text(*r.topic().find("window"), "paper-own-window"), std::string("false"));
    const auto ok = r.session->send(
        r.id, {commands::kRememberWindow,
               Value::object({{"values", Value::object({{"paper-own-window", true}, {"paper-x", 40}, {"paper-width", 380}})}})});
    CHECK(r.fe.reply(ok)->done);
    CHECK(r.file.boolean("window", sett::kPaperOwnWindowKey));
    CHECK_EQ(r.file.integer("window", "paper-width"), 380L);
    CHECK_EQ(read::text(*r.topic().find("window"), "paper-x"), std::string("40"));
    const auto no = r.session->send(
        r.id, {commands::kRememberWindow, Value::object({{"values", Value::object({{"paper-y", 5}, {"colour", "red"}})}})});
    CHECK(!r.fe.reply(no)->done);
    CHECK(r.file.text("window", "paper-y").empty());
}

// The program folder of a product with a program loader has the family's
// label, one row; any other open folder is named after its kind.
TEST(program_folders_labelled_by_the_family) {
    sett::ProductDecl decl = sett::test::testProduct();   // its own: presets, listings
    for (sett::KeyDecl& k : sett::family::programFolders()) decl.keys.push_back(std::move(k));
    std::vector<std::string> labels;
    for (const auto& s : familySections(decl).sections)
        if (s.title == "Folders")
            for (const auto& row : s.rows) labels.push_back(row.key + "=" + row.label);
    CHECK_EQ(labels, (std::vector<std::string>{"presets=Presets folder", "listings=Listings folder",
                                               "programs=Programs folder"}));
}

// ── The window of a product with pages ──────────────────────────────────

namespace {

DialogSpec pagedSpec() {
    const auto& decl = sett::test::testProduct();
    DialogRow flag = settingRow(decl, "test", "flag", "Flag");
    flag.beside = "Let it";
    DialogRow state{DialogRow::Widget::Status, "test", "state", "State"};
    state.action = "Copy";
    DialogSpec spec;
    spec.pages = {{"general", "General", "Start", "How it starts",
                   {{"Start", {settingRow(decl, "startup", "model"), settingRow(decl, "preset", "Model-A")}, "start"}}},
                  {"more", "More", "The rest", "All else",
                   {{"Values", {flag, settingRow(decl, "test", "port", "Port"), state}, "values"},
                    {"Dialogs", {{DialogRow::Widget::StartFolder, "folders", "presets", "Presets"}}, "dialogs"}}}};
    return spec;
}

ShownSettings paged(const Rig& r, const std::map<std::string, SettingState>& states = {}) {
    ShellInputs in;
    in.settings = r.topic();
    in.presetList = st::presetList();
    in.settingStates = states;
    return settingsWindow(in, pagedSpec());
}

} // namespace

TEST(settings_window_pages_and_rows) {
    Rig r;
    CHECK(settingsWindow(ShellInputs{}, familySections(sett::test::testProduct())).pages.empty());   // the dialog's product
    const auto w = paged(r, {{"test.state", {"Open", "/a/b"}}});
    CHECK_EQ(w.pages.size(), std::size_t{2});
    CHECK_EQ(w.page, std::string("general"));
    CHECK_EQ(w.message, std::string(kChangesApply));
    CHECK(w.problem.empty());
    CHECK_EQ(std::string(find(w.pages[0].sections, "startup.model")->name), std::string("Startup model, Start"));
    const auto flag = find(w.pages[1].sections, "test.flag");
    CHECK(flag->row.widget == DialogRow::Widget::Checkbox && flag->beside == "Let it" && flag->resetTip == "Reset to off");
    CHECK_EQ(std::string(find(w.pages[1].sections, "test.port")->beside), std::string("1024 to 65535"));   // the range, without a unit
    CHECK_EQ(std::string(find(w.pages[1].sections, "test.state")->state.copy), std::string("/a/b"));
    CHECK_EQ(std::string(find(w.pages[1].sections, "folders.presets")->resetTip), std::string("Reset to the folder used last"));
}

TEST(settings_window_reset_and_hint) {
    Rig r;
    CHECK(!find(paged(r).pages[0].sections, "startup.model")->resettable);
    CHECK(find(paged(r).pages[0].sections, "startup.model")->hint.find("ran last: now the Model-") != std::string::npos);
    r.set("startup", "model", "Model-A");
    const auto model = find(paged(r).pages[0].sections, "startup.model");
    CHECK(model->resettable);
    CHECK_EQ(model->resetTip, std::string("Reset to Last used"));
    CHECK_EQ(model->hint, std::string("Starts the Model-A."));
}

TEST(settings_window_problem_replaces_the_message) {
    Rig r(false);
    const auto w = paged(r);
    CHECK_EQ(w.message, std::string(kChangesNotSaved));
    CHECK(!w.problem.empty());
}

// The page shown last is a [window] key; one the product has not counts as none.
TEST(settings_window_opens_on_the_last_page) {
    Rig r;
    ShellInputs in;
    in.settings = Value::object({{"window", Value::object({{sett::kSettingsSectionKey, "more"}})}});
    CHECK_EQ(std::string(settingsWindow(in, pagedSpec()).page), std::string("more"));
    in.settings = Value::object({{"window", Value::object({{sett::kSettingsSectionKey, "gone"}})}});
    CHECK_EQ(std::string(settingsWindow(in, pagedSpec()).page), std::string("general"));
}

// A startup preset's default is its first value where a new file takes it;
// a key the file lacks was changed by nobody.
TEST(reset_goes_to_the_first_value) {
    sett::ProductDecl decl = sett::test::testProduct();
    for (auto& k : decl.keys)
        if (k.section == "preset" && k.key == "Model-A") k.firstValue = "examples:startup/a.test";
    const auto* key = decl.find("preset", "Model-A");
    const sett::test::TempDir home{"calcu-shell-first"};
    CHECK_EQ(sett::SettingsFile::open(decl, home.str() + "/a.ini").resetValue(*key), std::string("examples:startup/a.test"));
    CHECK_EQ(sett::SettingsFile::open(decl, home.str() + "/b.ini", false).resetValue(*key), std::string());
}

// ── The table of models ─────────────────────────────────────────────────

namespace {

// A group of two, of which one has ROMs, and a model alone with none.
const sett::ProductDecl& grouped() {
    static const sett::ProductDecl decl = [] {
        sett::ProductDecl d = sett::test::testProduct();
        d.models = {"Model-A", "Model-B", "Model-C"};
        d.modelGroups = {{"Model-A", "Model-B"}, {"Model-C"}};
        std::erase_if(d.keys, [](const sett::KeyDecl& k) { return k.section == "preset"; });
        d.keys.push_back(sett::family::defaultModel(d.modelGroups[0]));
        d.keys.push_back(sett::family::rom("Model-A", {"V1", "V2"}, "V2"));
        for (const auto& g : d.modelGroups) d.keys.push_back(sett::family::presetFor(g, ""));
        return d;
    }();
    return decl;
}

ShownSettings models(const Rig& r) {
    DialogRow start = settingRow(grouped(), "startup", "model");
    start.choices = {{"last", "Last used"}, {"Model-A", "Model-A / B"}, {"Model-C", "Model-C"}};
    DialogSpec spec;
    spec.pages = {{"general", "General", "", "", {{"Start", {start}, "start"}}},
                  {"models", "Models", "", "", {}, "An intro.", "A short one.", grouped().modelGroups}};
    ShellInputs in;
    in.settings = r.topic();
    in.presetList = st::presetList();
    return settingsWindow(in, spec);
}

} // namespace

TEST(models_table_cells) {
    Rig r(true, {}, grouped());
    auto w = models(r);
    CHECK_EQ(w.pages[1].groups.size(), std::size_t{2});
    ShownGroup ab = w.pages[1].groups[0], c = w.pages[1].groups[1];
    CHECK_EQ(ab.label, std::string("Model-A / B"));
    // The most powerful model is the default: the empty value under its name.
    CHECK_EQ(choiceText(*ab.cells[0].row), std::string("Model-A=Model-A;=Model-B;"));
    CHECK_EQ(ab.cells[0].row->name, std::string("Default model of Model-A / B"));
    // It has one ROM, the other model a choice: the control stays, disabled.
    CHECK(ab.cells[1].row && !ab.cells[1].row->state.enabled);
    CHECK_EQ(ab.cells[1].row->state.reason, std::string("The Model-B has one ROM"));
    CHECK_EQ(choiceText(*ab.cells[1].row), std::string("=One ROM;"));
    // Where there is never a choice: text.
    CHECK(!c.cells[0].row && c.cells[0].text == "Model-C" && !c.cells[1].row && c.cells[1].text == "One ROM");
    CHECK(c.cells[2].row->chooseLabel == kChooseLabel);

    CHECK(r.fe.reply(r.set("default-model", "Model-A", "Model-A"))->done);
    ab = models(r).pages[1].groups[0];
    CHECK(ab.cells[0].row->resettable);
    CHECK_EQ(ab.cells[0].row->resetTip, std::string("Reset to Model-B"));
    CHECK_EQ(ab.cells[1].row->name, std::string("ROM of Model-A"));
    CHECK_EQ(choiceText(*ab.cells[1].row), std::string("V1=V1;=V2;"));
    CHECK(ab.cells[1].row->state.enabled && !ab.cells[1].row->resettable);
    // The default written out is the default.
    CHECK(r.fe.reply(r.set("rom", "Model-A", "V2"))->done);
    CHECK(!models(r).pages[1].groups[0].cells[1].row->resettable);
}

TEST(startup_model_names_a_group) {
    Rig r(true, {}, grouped());
    CHECK(r.fe.reply(r.set("startup", "model", "Model-A"))->done);
    CHECK_EQ(std::string(find(models(r).pages[0].sections, "startup.model")->hint), std::string("Starts the Model-B, the default model of its group."));
    CHECK(r.fe.reply(r.set("startup", "model", "Model-B"))->done);   // any of its models
    CHECK_EQ(std::string(find(models(r).pages[0].sections, "startup.model")->value), std::string("Model-A"));
    CHECK(r.fe.reply(r.set("startup", "model", "Model-C"))->done);
    CHECK_EQ(std::string(find(models(r).pages[0].sections, "startup.model")->hint), std::string("Starts the Model-C."));
}

// A preset file by its name, with the whole path as the tooltip; one that is
// gone is told on every page.
TEST(missing_preset_file_is_told) {
    Rig r(true, {}, grouped());
    const std::string there = r.home.str() + "/lab.yaml";
    sett::test::writeText(there, "x");
    CHECK(r.fe.reply(r.set("preset", "Model-C", there))->done);
    auto w = models(r);
    CHECK(!w.pages[1].groups[1].cells[2].row->problem && w.problem.empty());
    CHECK(contains(choiceText(*w.pages[1].groups[1].cells[2].row), "=lab.yaml;"));
    CHECK_EQ(std::string(w.pages[1].groups[1].cells[2].row->tip), std::string("~/lab.yaml"));

    std::filesystem::remove(there);
    CHECK(r.fe.reply(r.set("test", "flag", "true"))->done);   // any change looks again
    w = models(r);
    CHECK(w.pages[1].groups[1].cells[2].row->problem);
    CHECK(contains(choiceText(*w.pages[1].groups[1].cells[2].row), "=Missing: lab.yaml;"));
    CHECK_EQ(w.message, std::string("Model-C: preset lab.yaml not found. It starts without a preset."));
    CHECK(contains(w.problem, "~/lab.yaml"));
    // A bundled one that is not in the list.
    CHECK(r.fe.reply(r.set("preset", "Model-C", "examples:startup/gone.test"))->done);
    CHECK(contains(models(r).message, "preset gone.test not found"));
    CHECK(r.fe.reply(r.set("preset", "Model-A", "examples:startup/a.test"))->done);
    CHECK(!models(r).pages[1].groups[0].cells[2].row->problem);
}

// ── The save folder's box ───────────────────────────────────────────────

TEST(save_folder_box) {
    static const sett::ProductDecl decl = [] {
        sett::ProductDecl d = sett::test::testProduct();
        d.folders = {{sett::Folder::Floppies, "Floppies", "disk images"}, {sett::Folder::Traces, "Traces", "traces"}};
        return d;
    }();
    Rig r(true, {}, decl);
    auto box = [&] {
        DialogSpec spec;
        spec.pages = {{"folders", "Folders", "", "", {saveFolderBox(decl, "Home", "~/Test")}}};
        ShellInputs in;
        in.settings = r.topic();
        return settingsWindow(in, spec).pages[0].sections[0];
    };
    CHECK_EQ(choiceText(box().rows[1]), std::string("Floppies=disk images;Traces=traces;"));
    const std::string good = r.home.str() + "/saves";
    CHECK(r.fe.reply(r.set("storage", "save-folder", good))->done);
    CHECK(std::filesystem::is_directory(good + "/Floppies") && std::filesystem::is_directory(good + "/Traces"));
    ShownRow row = box().rows[0];
    CHECK(!row.problem && row.hint == kFolderNotMoved && row.shown == "~/saves");
    CHECK_EQ(row.resetTip, std::string("Reset to ~/Test"));

    sett::test::writeText(r.home.str() + "/file", "x");
    CHECK(r.fe.reply(r.set("storage", "save-folder", r.home.str() + "/file/saves"))->done);
    row = box().rows[0];
    CHECK(row.problem && row.hint == kFolderNotUsable && contains(row.tip, "file/saves"));
    // The disk is back.
    std::filesystem::remove(r.home.str() + "/file");
    r.session->send(r.id, {commands::kCheckFolders, {}});
    CHECK(!box().rows[0].problem);
    CHECK(std::filesystem::is_directory(r.home.str() + "/file/saves/Floppies"));
    CHECK(r.fe.reply(r.set("storage", "save-folder", good))->done);
    CHECK(!box().rows[0].problem);
}

TEST(open_folder_label_by_platform) {
    CHECK_EQ(std::string(openFolderLabel(sett::HostOs::MacOS)), std::string("Open in Finder"));
    CHECK_EQ(std::string(openFolderLabel(sett::HostOs::Windows)), std::string("Open in Explorer"));
    CHECK_EQ(std::string(openFolderLabel(sett::HostOs::Linux)), std::string("Open folder"));
}
