// app/Settings, app/AppPaths.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "EveryModel.hpp"
#include "Files.hpp"
#include "TempFolder.hpp"
#include "TestSettings.hpp"
#include "app/AppPaths.hpp"
#include "settings/Paths.hpp"
#include "settings/PlatformBase.hpp"
#include "settings/SettingsFile.hpp"
#include "settings/Startup.hpp"
#include "TestHarness.hpp"

namespace {

namespace fs = std::filesystem;
namespace cs = calcu::settings;
using Model = calcu::machine::ModelId;
using cu1600::OpenFolder;

using calcu::testing::readText;

using TempDir = calcu::testing::TempFolder;

// The file is Calc-U-1600.ini and holds these keys with these defaults.
TEST(settings_declaration_keys_and_defaults) {
    const cs::ProductDecl& d = cu1600::settingsDecl();
    CHECK_EQ(d.productName, std::string("Calc-U-1600"));
    CHECK(cs::checkDeclaration(d).empty());
    for (const std::string& p : cs::checkDeclaration(d)) std::fprintf(stderr, "  %s\n", p.c_str());
    std::vector<std::string> models;
    for (const cu1600::test::EveryModel& m : cu1600::test::kEveryModel) models.push_back(m.id);
    CHECK(d.models == models);

    // Every key, in order, with its default; nothing else (no hardware): the
    // groups' with a choice of models, the models' with a choice of ROMs, the
    // groups' presets.
    std::vector<std::pair<std::string, std::string>> expected = {{"startup.model", "last"}, {"startup.last-model", ""}};
    for (const auto& group : cu1600::test::everyGroup())
        if (group.size() > 1) expected.push_back({"default-model." + group.front(), ""});
    for (const char* m : {"PC-1500", "PC-1600", "PC-1360", "PC-1350", "PC-1350J"}) expected.push_back({std::string("rom.") + m, ""});
    for (const auto& group : cu1600::test::everyGroup()) expected.push_back({"preset." + group.front(), ""});
    const std::vector<std::pair<std::string, std::string>> others = {
        {"storage.save-folder", ""},
        {"trace.max-file-size-mb", "50"},   {"sound.volume", "50"},
        {"app-log.level", "default"},
        {"debug.dap-enabled", "false"},
        {"debug.dap-port", "32168"},
        {"folders.presets", ""},            {"folders.programs", ""},
        {"folders.host-drive-1600", ""},    {"folders.host-drive-1500", ""},
        {"folders.host-drive-1403", ""},
        {"window.x", ""},                   {"window.y", ""},
        {"window.width", "900"},            {"window.height", "700"},
        {"window.paper-own-window", "false"},
        {"window.paper-x", ""},             {"window.paper-y", ""},
        {"window.paper-width", "400"},      {"window.paper-height", "640"},
        {"window.settings-section", ""},
    };
    expected.insert(expected.end(), others.begin(), others.end());
    std::vector<std::pair<std::string, std::string>> actual;
    for (const cs::KeyDecl& k : d.keys) actual.emplace_back(k.section + "." + k.key, k.defaultValue);
    CHECK(actual == expected);

    // The app-written ones (last-model, [folders], [window]).
    std::set<std::string> byApp;
    for (const cs::KeyDecl& k : d.keys)
        if (k.writtenByApp) byApp.insert(k.section + "." + k.key);
    CHECK((byApp == std::set<std::string>{"startup.last-model", "folders.presets", "folders.programs",
                                          "folders.host-drive-1600", "folders.host-drive-1500",
                                          "folders.host-drive-1403", "window.x", "window.y",
                                          "window.width", "window.height", "window.paper-own-window",
                                          "window.paper-x", "window.paper-y", "window.paper-width",
                                          "window.paper-height", "window.settings-section"}));

    // [startup] model accepts last and the models.
    const cs::KeyDecl* model = d.find("startup", "model");
    CHECK(model != nullptr);
    CHECK(cs::accepts(d, *model, "last"));
    for (const std::string& v : models) CHECK(cs::accepts(d, *model, v));
    CHECK(!cs::accepts(d, *model, "PC1500"));

    // The typed calls read those keys.
    TestSettings t;
    cu1600::Settings& s = t.settings;
    CHECK(s.file().integer("trace", "max-file-size-mb") == 50);
    CHECK(!s.file().boolean("debug", "dap-enabled") && s.file().integer("debug", "dap-port") == 32168);
    CHECK(s.startupModelPreference() == "last");
    CHECK(s.file().text("storage", "save-folder").empty());
    for (Model m : {calcu::machine::ModelId{"PC-1500"}, calcu::machine::ModelId{"PC-1500A"}, calcu::machine::ModelId{"PC-1600"}}) CHECK(s.file().text("preset", m.value).empty());
    s.file().set("preset", "PC-1600", "examples:pc1600/basic/hanoi.pc1600");
    CHECK(t.file.text("preset", "PC-1600") == "examples:pc1600/basic/hanoi.pc1600");
    s.file().set("debug", "dap-enabled", "true");
    CHECK(t.file.raw("debug", "dap-enabled") == std::optional<std::string>("true") && s.file().boolean("debug", "dap-enabled"));
    s.file().set("trace", "max-file-size-mb", "7");
    CHECK(s.file().integer("trace", "max-file-size-mb") == 7);
    s.file().set("trace", "max-file-size-mb", "0");  // a value (no minimum); the trace session takes it as 50
    CHECK(s.file().integer("trace", "max-file-size-mb") == 0);
    s.setStartupModelPreference("PC-1600");
    CHECK(t.file.text("startup", "model") == "PC-1600");
}

// `last` without a model used before starts the PC-1500A.
TEST(startup_last_without_last_model_is_pc1500a) {
    TestSettings t;
    cu1600::Settings& s = t.settings;
    CHECK(!cu1600::sharpModel(s.file().text("startup", "last-model")));
    CHECK(s.startupModel() == calcu::machine::ModelId{"PC-1500A"});
    s.file().set("startup", "last-model", "PC-1600");
    CHECK(t.file.text("startup", "last-model") == "PC-1600");
    CHECK(s.startupModel() == calcu::machine::ModelId{"PC-1600"});
    s.file().set("startup", "model", "PC-1500");   // its group: the default model starts
    CHECK(s.startupModel() == calcu::machine::ModelId{"PC-1500A"});
    s.setStartupModelPreference("PC-1500");   // this model
    CHECK(s.startupModel() == calcu::machine::ModelId{"PC-1500"});
    CHECK_EQ(s.file().text("default-model", "PC-1500"), std::string("PC-1500"));
    s.setStartupModelPreference("PC1500");  // not a model's name: counts as last
    CHECK(s.startupModel() == calcu::machine::ModelId{"PC-1600"});
    s.setStartupModelPreference("last");
    t.file.set("startup", "last-model", "TI-59");  // not a model of this product
    CHECK(s.startupModel() == calcu::machine::ModelId{"PC-1500A"});
}

// A port outside 1024 to 65535 is 32168.
TEST(dap_port_outside_range_is_32168) {
    TestSettings t;
    cu1600::Settings& s = t.settings;
    for (int bad : {80, 1023, 65536, 0, -1}) {
        s.file().set("debug", "dap-port", std::to_string(bad));
        CHECK(s.file().integer("debug", "dap-port") == 32168);
    }
    t.file.set("debug", "dap-port", "abc");
    CHECK(s.file().integer("debug", "dap-port") == 32168);
    for (int good : {1024, 40000, 65535}) {
        s.file().set("debug", "dap-port", std::to_string(good));
        CHECK(s.file().integer("debug", "dap-port") == good);
    }
}

// The product's kinds of folder and their keys in [folders] (the rule
// -- a fixed folder, else the one last used -- is the library's:
// library/settings/tests/startup_tests.cpp,
// open_folder_fixed_else_last_used_else_home).
TEST(folders_product_kinds) {
    const std::pair<OpenFolder, const char*> kinds[] = {{OpenFolder::Samples, "presets"},
                                                         {OpenFolder::HostDrive1600, "host-drive-1600"},
                                                         {OpenFolder::HostDrive1500, "host-drive-1500"},
                                                         {OpenFolder::HostDrive1403, "host-drive-1403"}};
    for (const auto& [folder, key] : kinds) CHECK_EQ(std::string(cu1600::openFolderKind(folder)), std::string(key));
    // Every model has the folder of the models whose files it reads.
    for (const auto& m : cu1600::sharpModels()) {
        const bool pc1500 = m.value.rfind("PC-150", 0) == 0;
        CHECK(cu1600::hostDriveFolder(m) == (m.value == "PC-1600" ? OpenFolder::HostDrive1600
                                             : pc1500             ? OpenFolder::HostDrive1500
                                                                  : OpenFolder::HostDrive1403));
    }
}

// A file with the one key host-drive: the PC-1600 and the SC61860 models start where they did.
TEST(host_drive_folder_of_an_older_file) {
    TempDir tmp("calcu1600-settings-host-drive");
    const std::string ini = (tmp.path() / "Calc-U-1600.ini").generic_string();
    calcu::testing::writeText(ini, "format-version = 1\n[folders]\nhost-drive = fixed:/drive\n");
    const cs::SettingsFile file = cs::SettingsFile::open(cu1600::settingsDecl(), ini);
    CHECK_EQ(file.text("folders", "host-drive-1600"), std::string("fixed:/drive"));
    CHECK_EQ(file.text("folders", "host-drive-1403"), std::string("fixed:/drive"));
    CHECK_EQ(file.text("folders", "host-drive-1500"), std::string());
    CHECK(!file.raw("folders", "host-drive"));
}

// [window] without a place: 900 x 700, the panels below the faceplate.
TEST(window_size_default_900x700) {
    TempDir tmp("calcu1600-settings-window");
    cs::SettingsFile file = cs::SettingsFile::open(cu1600::settingsDecl(), (tmp.path() / "Calc-U-1600.ini").generic_string());
    CHECK(cs::windowPlace(file, "") == (cs::WindowPlace{std::nullopt, std::nullopt, 900, 700}));
}

// The first start has every default and writes the file at
// that moment, with its version and every key. Nothing is taken from a
// platform store (that no frontend uses one: CTest CalcU1600NoPlatformSettings).
TEST(first_start_defaults_and_writes_file) {
    TempDir tmp("calcu1600-settings-first-start");
    cs::HostDirs dirs = testHostDirs((tmp.path() / "home").generic_string());
    const std::string path = cs::settingsFilePath(cu1600::settingsDecl(), dirs);
    CHECK(path == (tmp.path() / "home" / "settings" / "Calc-U-1600" / "Calc-U-1600.ini").generic_string());
    CHECK(!fs::exists(path));

    cs::SettingsFile file = cs::SettingsFile::open(cu1600::settingsDecl(), path);
    CHECK(file.outcome() == cs::Outcome::Created);
    CHECK(fs::exists(path));
    const std::string text = readText(path);
    // The defaults but each group's startup preset (its first value).
    std::string want = cs::SettingsFile::defaultText(cu1600::settingsDecl());
    std::set<std::string> done;
    for (const cu1600::test::EveryModel& e : cu1600::test::kEveryModel) {
        if (!*e.startupPreset || !done.insert(e.group).second) continue;
        const char* const m = e.group;   // the key: the group's first model has its name
        const char* const preset = e.startupPreset;
        const std::string empty = std::string(m) + " =\n";
        const auto at = want.find(empty, want.find("[preset]"));
        CHECK(at != std::string::npos);
        if (at == std::string::npos) continue;
        want.replace(at, empty.size(), std::string(m) + " = examples:" + preset + "\n");
    }
    CHECK(text == want);
    CHECK(text.rfind("format-version = 1\n", 0) == 0);

    cu1600::Settings s(file);
    CHECK(s.startupModel() == calcu::machine::ModelId{"PC-1500A"});
    CHECK(cs::windowPlace(s.file(), "").width == 900 && s.file().integer("debug", "dap-port") == 32168 && s.file().integer("trace", "max-file-size-mb") == 50);

    // The save folder is ~/Calc-U-1600 on Qt6.
    cu1600::AppPaths paths(s, dirs, cu1600::BundleDirs{(tmp.path() / "bundle").generic_string(), {}});
    CHECK(paths.places().saveFolder() == (tmp.path() / "home" / "Calc-U-1600").generic_string());
    CHECK(paths.places().settingsFile() == path);
}

// The groups in ascending order, the most powerful model last; a default model
// for the groups with a choice, a ROM for the models with one.
TEST(model_groups_default_model_and_rom) {
    const cs::ProductDecl& d = cu1600::settingsDecl();
    CHECK(d.modelGroups == cu1600::test::everyGroup());
    TestSettings t;
    CHECK_EQ(cs::defaultModel(t.file, "PC-1401"), std::string("PC-1402"));
    CHECK_EQ(cs::defaultModel(t.file, "PC-1350J"), std::string("PC-1350"));   // the export model, not the last
    CHECK_EQ(cs::defaultModel(t.file, "PC-1403"), std::string("PC-1403H"));
    CHECK_EQ(cs::defaultModel(t.file, "PC-1500"), std::string("PC-1500A"));
    CHECK_EQ(cs::defaultModel(t.file, "PC-1600"), std::string("PC-1600"));
    CHECK((d.find("rom", "PC-1500")->choices == std::vector<std::string>{"", "A01", "A03", "A04"}));
    CHECK((d.find("rom", "PC-1600")->choices == std::vector<std::string>{"", "New", "Old"}));
}

// The folders 1.0.0 could set apart no longer apply.
TEST(folders_set_apart_in_1_0_0_are_ignored) {
    TempDir tmp("calcu1600-settings-1.0.0-folders");
    const std::string path = (tmp.path() / "Calc-U-1600.ini").generic_string();
    calcu::testing::writeText(path, "format-version = 1\n[storage]\nsave-folder = /mine\ncassette-folder = /tapes\n"
                                    "[trace]\nfolder = /traces\n[serial]\nlink-folder = /links\n");
    cs::SettingsFile file = cs::SettingsFile::open(cu1600::settingsDecl(), path);
    const cs::Paths p(file, testHostDirs((tmp.path() / "home").generic_string()));
    CHECK(p.saveFolder() == "/mine" && p.cassetteFolder() == "/mine/Cassettes");
    CHECK(p.traceFolder() == std::optional<std::string>("/mine/Traces"));
    CHECK(p.serialLinkFolder() == std::optional<std::string>("/mine"));
}

// A settings file of 1.0.0: the same machine starts, the bundled presets
// follow their new names, the user's own stay.
TEST(settings_of_1_0_0_taken_over) {
    TempDir tmp("calcu1600-settings-1.0.0");
    const std::string path = (tmp.path() / "Calc-U-1600.ini").generic_string();
    calcu::testing::writeText(path, "format-version = 1\n[startup]\nmodel = PC-1500\nlast-model = PC-1500\n[preset]\n"
                                    "PC-1500 = examples:startup/default-pc1500.pc1500\n"
                                    "PC-1500A = examples:startup/default-pc1500a.pc1500a\nPC-1600 = /lab.pc1600\n"
                                    "[sound]\nvolume = 20\n");
    cs::SettingsFile file = cs::SettingsFile::open(cu1600::settingsDecl(), path);
    CHECK_EQ(cs::startupModel(file), std::string("PC-1500"));
    CHECK_EQ(cs::defaultModel(file, "PC-1500A"), std::string("PC-1500"));
    CHECK_EQ(cs::startupPreset(file, "PC-1500A"), std::string("examples:pc1500/startup/default-pc1500.pc1500"));
    CHECK_EQ(cs::startupPreset(file, "PC-1600"), std::string("/lab.pc1600"));
    CHECK(file.takenOver().empty() && file.integer("sound", "volume") == 20);
    CHECK(readText(path).find("PC-1500A") == std::string::npos);
}

// A bundled startup preset under its path in a file of 1.0.0.
TEST(startup_preset_paths_of_1_0_0) {
    TempDir tmp("calcu1600-settings-paths");
    const std::string path = (tmp.path() / "Calc-U-1600.ini").generic_string();
    calcu::testing::writeText(path, "format-version = 1\n[preset]\nPC-1600 = examples:startup/default-pc1600.pc1600\n");
    cs::SettingsFile file = cs::SettingsFile::open(cu1600::settingsDecl(), path);
    CHECK_EQ(cs::startupPreset(file, "PC-1600"), std::string("examples:pc1600/startup/default-pc1600.pc1600"));
}

// Qt6 and the Web use the one declaration.
TEST(web_and_qt6_share_declaration) {
    // Both frontends open their file through cu1600::settingsDecl(), one
    // declaration: one set of names, values and defaults.
    // The Web's place: /persist/settings/Calc-U-1600/Calc-U-1600.ini.
    cs::HostDirs web;
    web.frontend = cs::FrontendKind::Web;
    web.home = "/persist";
    web.settingsBase = cs::settingsBaseFor(cs::HostOs::Web, {}, "/persist", "/persist/settings");
    web.saveFolder = "/persist/Calc-U-1600";
    CHECK(cs::settingsFilePath(cu1600::settingsDecl(), web) == "/persist/settings/Calc-U-1600/Calc-U-1600.ini");
}

// The keys the Web has no use for are kept in the file and ignored.
TEST(web_keeps_and_ignores_dap_serial_window_folders) {
    TempDir tmp("calcu1600-settings-web-keeps");
    const fs::path ini = tmp.path() / "settings" / "Calc-U-1600" / "Calc-U-1600.ini";
    std::string text = cs::SettingsFile::defaultText(cu1600::settingsDecl());
    auto put = [&](const std::string& from, const std::string& to) {
        const auto at = text.find(from);
        CHECK(at != std::string::npos);
        if (at != std::string::npos) text.replace(at, from.size(), to);
    };
    put("dap-enabled = false", "dap-enabled = true");
    put("save-folder =", "save-folder = /elsewhere");
    put("width = 900", "width = 1200");
    put("host-drive-1600 =", "host-drive-1600 = fixed:/drive");
    text += "\n[unknown]\nkept = yes\n";
    calcu::testing::writeText(ini, text);

    cs::HostDirs web;
    web.frontend = cs::FrontendKind::Web;
    web.home = (tmp.path() / "persist").generic_string();
    web.settingsBase = (tmp.path() / "settings").generic_string();
    web.saveFolder = (tmp.path() / "persist" / "Calc-U-1600").generic_string();
    cs::SettingsFile file = cs::SettingsFile::open(cu1600::settingsDecl(), ini.generic_string());
    CHECK(file.outcome() == cs::Outcome::Read);
    cu1600::Settings s(file);
    cu1600::AppPaths paths(s, web, cu1600::BundleDirs{(tmp.path() / "bundle").generic_string(), {}});
    // Ignored: the save folder override (Qt6 only). The media lie in the save
    // folder itself: nobody could sort those of an earlier release there.
    CHECK(paths.places().folder(cs::Folder::Floppies) == std::optional<std::string>(web.saveFolder));
    CHECK(paths.places().saveFolder() == web.saveFolder);
    CHECK(paths.places().serialLinkFolder() == std::optional<std::string>(web.saveFolder));
    CHECK(!paths.places().traceFolder());  // no trace folder on the Web

    // A change the Web makes keeps them.
    s.setStartupModelPreference("PC-1600");
    s.file().set("preset", "PC-1500", "examples:x.pc1500");
    const std::string after = readText(ini);
    for (const char* line : {"dap-enabled = true", "save-folder = /elsewhere",
                             "width = 1200", "host-drive-1600 = fixed:/drive", "kept = yes", "model = PC-1600",
                             "PC-1500 = examples:x.pc1500"})
        CHECK(after.find(line) != std::string::npos);
}

TEST(test_app_paths) {
    TempDir tmp("calcu-shared-paths-test");
    const fs::path& root = tmp.path();
    const std::string home = (root / "home").generic_string();
    TestSettings t;
    cu1600::Settings& s = t.settings;
    cu1600::AppPaths paths(s, testHostDirs(home), cu1600::BundleDirs{(root / "bundle").generic_string(), {}});

    // The folders as the library gives them; a label shows the home as `~`.
    const calcu::settings::Paths& p = paths.places();
    CHECK(p.saveFolder() == home + "/Calc-U-1600");
    CHECK(p.cassetteFolder() == home + "/Calc-U-1600/Cassettes");
    CHECK(p.traceFolder() == std::optional<std::string>(home + "/Calc-U-1600/Traces"));
    CHECK(p.screenshotFolder() == std::optional<std::string>(home + "/Calc-U-1600/Screenshots"));
    CHECK(p.folder(cs::Folder::Modules) == std::optional<std::string>(home + "/Calc-U-1600/Memory modules"));
    CHECK(p.folder(cs::Folder::RamCards) == std::optional<std::string>(home + "/Calc-U-1600/RAM cards"));
    CHECK(p.folder(cs::Folder::Floppies) == std::optional<std::string>(home + "/Calc-U-1600/Floppies"));
    CHECK(p.serialLinkFolder() == std::optional<std::string>(home + "/Calc-U-1600"));
    CHECK(!fs::exists(home + "/Calc-U-1600"));   // asking makes no folder
    CHECK(paths.displayPath(home + "/Calc-U-1600/x.module.yaml") == "~/Calc-U-1600/x.module.yaml");
    CHECK(paths.displayPath(home + "/Documents/y") == "~/Documents/y");
    CHECK(paths.displayPath(home + "-other/y") == home + "-other/y");
    CHECK(paths.displayPath("/elsewhere") == "/elsewhere");

    t.file.set("storage", "save-folder", (root / "saves").generic_string());
    CHECK(p.saveFolder() == (root / "saves").generic_string());
    CHECK(p.cassetteFolder() == (root / "saves" / "Cassettes").generic_string());
    CHECK(p.traceFolder() == std::optional<std::string>((root / "saves" / "Traces").generic_string()));
    CHECK(p.serialLinkFolder() == std::optional<std::string>((root / "saves").generic_string()));

    fs::create_directories(root / "saves");
    std::ofstream((root / "saves" / "f.txt").string()) << "x";
    CHECK(cu1600::isUnderDir((root / "saves" / "f.txt").generic_string(), (root / "saves").generic_string()));
    CHECK(cu1600::isUnderDir((root / "saves").generic_string(), (root / "saves").generic_string()));
    fs::create_directories(root / "saves-backup");
    CHECK(!cu1600::isUnderDir((root / "saves-backup").generic_string(), (root / "saves").generic_string()));
    CHECK(!cu1600::isUnderDir((root / "missing").generic_string(), (root / "saves").generic_string()));
}

} // namespace
