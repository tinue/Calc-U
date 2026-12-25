#include "TestHarness.hpp"
#include "settings/tests/TestProduct.hpp"
#include "settings/OpenFolders.hpp"
#include "settings/Startup.hpp"
#include <optional>
#include <string>
#include <vector>

// The startup model and preset, and the folders file dialogs start in. The
// trace size is in settings_file_tests.cpp.

using namespace calcu::settings;
using namespace calcu::settings::test;

namespace {
std::string iniPath(const TempDir& dir) { return dir / "Test-Product/Test-Product.ini"; }
SettingsFile withValues(const TempDir& dir, const std::string& body) {
    const std::string ini = dir / "Test-Product/Test-Product.ini";
    writeText(ini, "format-version = 1\n" + body);
    return SettingsFile::open(testProduct(), ini);
}
} // namespace

TEST(startup_model_last_or_name_else_last) {
    TempDir dir;
    // The default is `last`.
    CHECK_EQ(SettingsFile::defaultsOnly(testProduct()).text("startup", "model"), std::string("last"));
    // A model's name.
    CHECK_EQ(startupModel(withValues(dir, "[startup]\nmodel = Model-A\nlast-model = Model-B\n")),
             std::string("Model-A"));
    // `last` takes the model used last.
    CHECK_EQ(startupModel(withValues(dir, "[startup]\nmodel = last\nlast-model = Model-A\n")),
             std::string("Model-A"));
    // A value that is neither counts as `last`.
    for (const char* v : {"TI-59", "model-a", "", "first"})
        CHECK_EQ(startupModel(withValues(dir, std::string("[startup]\nmodel = ") + v + "\nlast-model = Model-A\n")),
                 std::string("Model-A"));
    // `last` and no model was used before: the product's fallback.
    CHECK_EQ(startupModel(withValues(dir, "[startup]\nmodel = last\n")), std::string("Model-B"));
    CHECK_EQ(startupModel(SettingsFile::defaultsOnly(testProduct())), std::string("Model-B"));
}

TEST(last_model_not_a_model_gives_fallback) {
    TempDir dir;
    for (const char* v : {"PC-1500A", "Model-C", "model-a", "3"})
        CHECK_EQ(startupModel(withValues(dir, std::string("[startup]\nmodel = last\nlast-model = ") + v + "\n")),
                 std::string("Model-B"));
}

TEST(startup_model_among_those_that_run) {
    TempDir dir;
    const std::vector<std::string> onlyA{"Model-A"}, both{"Model-A", "Model-B"}, onlyB{"Model-B"};
    const SettingsFile f = withValues(dir, "[startup]\nmodel = Model-A\nlast-model = Model-B\n");
    CHECK_EQ(startupModel(f, both), std::string("Model-A"));
    CHECK_EQ(startupModel(f, onlyB), std::string("Model-B"));   // the setting cannot run: last-model
    const SettingsFile last = withValues(dir, "[startup]\nmodel = last\nlast-model = Model-A\n");
    CHECK_EQ(startupModel(last, onlyB), std::string("Model-B"));   // nor last-model: the fallback
    const SettingsFile fallbackOut = withValues(dir, "[startup]\nmodel = last\n");
    CHECK_EQ(startupModel(fallbackOut, onlyA), std::string("Model-A"));   // nor the fallback: the first that runs
    CHECK_EQ(startupModel(fallbackOut, {}), std::string("Model-B"));      // nothing runs: the fallback
    // Reads only.
    CHECK_EQ(f.text("startup", "model"), std::string("Model-A"));
}

TEST(startup_preset_per_model_empty_means_none) {
    TempDir dir;
    const SettingsFile f =
        withValues(dir, "[preset]\nModel-A = examples/hello.preset.yaml\nModel-B =\n");
    CHECK_EQ(startupPreset(f, "Model-A"), std::string("examples/hello.preset.yaml"));
    CHECK_EQ(startupPreset(f, "Model-B"), std::string(""));  // empty: no startup preset
    // One key per model, named after the model.
    const SettingsFile none = withValues(dir, "");
    CHECK_EQ(startupPreset(none, "Model-A"), std::string(""));  // missing: none
    CHECK(testProduct().find("preset", "Model-A") && testProduct().find("preset", "Model-B"));
    CHECK(testProduct().find("PRESET", "model-a"));
}

TEST(open_folder_fixed_else_last_used_else_home) {
    TempDir dir;
    SettingsFile f = withValues(dir, "");
    // Nothing set: the home folder.
    CHECK_EQ(openStartFolder(f, "presets", "/home/u"), std::string("/home/u"));
    // A pick is remembered, per kind.
    CHECK(rememberOpenFolder(f, "presets", "/home/u/presets").ok);
    CHECK_EQ(openStartFolder(f, "presets", "/home/u"), std::string("/home/u/presets"));
    CHECK_EQ(openStartFolder(f, "listings", "/home/u"), std::string("/home/u"));
    CHECK(!hasFixedOpenFolder(f, "presets"));
    // A fixed folder: picks do not change it.
    CHECK(setFixedOpenFolder(f, "presets", "~/fixed").ok);
    CHECK(hasFixedOpenFolder(f, "presets"));
    CHECK_EQ(f.text("folders", "presets"), std::string("fixed:~/fixed"));
    CHECK_EQ(openStartFolder(f, "presets", "/home/u"), std::string("/home/u/fixed"));
    CHECK(rememberOpenFolder(f, "presets", "/elsewhere").ok);
    CHECK_EQ(openStartFolder(f, "presets", "/home/u"), std::string("/home/u/fixed"));
    // Cleared: back to the folder last used, which the next pick sets.
    CHECK(setFixedOpenFolder(f, "presets", "").ok);
    CHECK(!hasFixedOpenFolder(f, "presets"));
    CHECK(rememberOpenFolder(f, "presets", "/picked").ok);
    CHECK_EQ(openStartFolder(f, "presets", "/home/u"), std::string("/picked"));
    // It is written to the file, one key per kind.
    const SettingsFile again = SettingsFile::open(testProduct(), dir / "Test-Product/Test-Product.ini");
    CHECK(again.raw("folders", "presets") == std::optional<std::string>("/picked"));
}

// A model's preset suffix: the ID in lower case without its dash.
TEST(preset_suffix_of_a_model) {
    CHECK_EQ(presetSuffix("TI-58C"), std::string(".ti58c"));
    CHECK_EQ(presetSuffix("PC-1403H"), std::string(".pc1403h"));
    CHECK(presetSuffixes(testProduct().models) == (std::vector<std::string>{".modela", ".modelb"}));
}

// The default model of a group and the ROM of a model.
TEST(default_model_and_rom) {
    CHECK_EQ(groupLabel({"PC-1500", "PC-1500A"}), std::string("PC-1500 / 1500A"));
    CHECK_EQ(groupLabel({"PC-1600"}), std::string("PC-1600"));
    ProductDecl d = testProduct();
    d.modelGroups = {{"Model-A", "Model-B"}};
    d.keys = {family::defaultModel(d.modelGroups[0]), family::rom("Model-A", {"V1", "V2"}, "V2")};
    CHECK(checkDeclaration(d).empty());
    SettingsFile f = SettingsFile::defaultsOnly(d);
    // Empty: the most powerful model, the last; asked with any of the group.
    CHECK_EQ(defaultModel(f, "Model-A"), std::string("Model-B"));
    CHECK(f.set("default-model", "Model-A", "Model-A").ok);
    CHECK_EQ(defaultModel(f, "Model-B"), std::string("Model-A"));
    {   // a default that is not the last
        ProductDecl first = d;
        first.keys = {family::defaultModel(d.modelGroups[0], "Model-A")};
        SettingsFile g = SettingsFile::defaultsOnly(first);
        CHECK_EQ(defaultModel(g, "Model-B"), std::string("Model-A"));
        CHECK(g.set("default-model", "Model-A", "Model-B").ok);
        CHECK_EQ(defaultModel(g, "Model-A"), std::string("Model-B"));
    }
    // A model of no group, or of another one, counts as missing.
    CHECK(f.set("default-model", "Model-A", "Model-C").ok);
    CHECK_EQ(defaultModel(f, "Model-A"), std::string("Model-B"));
    CHECK_EQ(defaultModel(SettingsFile::defaultsOnly(testProduct()), "Model-A"), std::string("Model-A"));

    CHECK(startupRom(f, "Model-A").empty() && startupRom(f, "Model-B").empty());
    CHECK(f.set("rom", "Model-A", "V1").ok);
    CHECK_EQ(startupRom(f, "Model-A"), std::string("V1"));
    CHECK(f.set("rom", "Model-A", "V3").ok);
    CHECK(startupRom(f, "Model-A").empty());
}

// ── Model groups: a file from before them ────────────────────────────────

namespace {

const ProductDecl& grouped() {
    static const ProductDecl decl = [] {
        ProductDecl d = testProduct();
        d.models = {"Model-A", "Model-B", "Model-C"};
        d.modelGroups = {{"Model-A", "Model-B"}, {"Model-C"}};
        d.keys = {family::startupModel(), family::startupLastModel(), family::defaultModel(d.modelGroups[0]),
                  family::presetFor(d.modelGroups[0], "examples:ab"), family::presetFor(d.modelGroups[1], "")};
        d.renamedPresets = {{"examples:b", "examples:ab"}};
        return d;
    }();
    return decl;
}

struct Opened {
    explicit Opened(const std::string& text) {
        writeText(iniPath(dir), "format-version = 1\n" + text);
        file.emplace(SettingsFile::open(grouped(), iniPath(dir)));
        // A second run changes nothing more.
        const std::string once = readText(iniPath(dir));
        CHECK_EQ(SettingsFile::open(grouped(), iniPath(dir)).takenOver().size(), std::size_t{0});
        CHECK_EQ(readText(iniPath(dir)), once);
    }
    std::string text(const char* section, const char* key) const { return file->text(section, key); }
    TempDir dir;
    std::optional<SettingsFile> file;
};

} // namespace

// The startup model becomes its group's default, and the app starts the same machine.
TEST(old_startup_model_becomes_the_groups_default) {
    const Opened a("[startup]\nmodel = Model-A\n");
    CHECK_EQ(a.text("default-model", "Model-A"), std::string("Model-A"));
    CHECK_EQ(startupModel(*a.file), std::string("Model-A"));
    const Opened b("[startup]\nmodel = Model-B\n");   // the default anyway; a group is named by its first model
    CHECK_EQ(b.text("default-model", "Model-A"), std::string());
    CHECK_EQ(b.text("startup", "model"), std::string("Model-A"));
    CHECK_EQ(startupModel(*b.file), std::string("Model-B"));
    const Opened c("[startup]\nmodel = Model-C\n");
    CHECK_EQ(startupModel(*c.file), std::string("Model-C"));
    CHECK_EQ(defaultModel(*c.file, "Model-A"), std::string("Model-B"));
}

// Once only: a group chosen later does not change its default.
TEST(startup_group_chosen_later_keeps_the_default_model) {
    Opened o("[startup]\nmodel = last\n");
    CHECK(o.file->set("startup", "model", "Model-A").ok);
    const SettingsFile again = SettingsFile::open(grouped(), iniPath(o.dir));
    CHECK_EQ(startupModel(again), std::string("Model-B"));
}

TEST(old_presets_per_model_become_the_groups) {
    // The default model's preset is taken; a dropped one is named.
    const Opened both("[startup]\nmodel = last\n[preset]\nModel-A = /mine-a\nModel-B = /mine-b\nModel-C = /c\n");
    // windows: ok, the setting's text as the file has it
    CHECK_EQ(both.text("preset", "Model-A"), std::string("/mine-b"));
    CHECK(!both.file->raw("preset", "Model-B"));
    // windows: ok, the setting's text as the file has it
    CHECK_EQ(both.text("preset", "Model-C"), std::string("/c"));
    CHECK(both.file->takenOver().size() == 1 && both.file->takenOver()[0].find("Model-A = /mine-a") != std::string::npos);
    CHECK_EQ(startupPreset(*both.file, "Model-B"), std::string("/mine-b"));   // asked with any model of the group
    const Opened first("[startup]\nmodel = Model-A\n[preset]\nModel-A = /mine-a\nModel-B = examples:b\n");
    // windows: ok, the setting's text as the file has it
    CHECK_EQ(first.text("preset", "Model-A"), std::string("/mine-a"));
    // Bundled ones of 1.0.0 under their present name; nothing is lost.
    const Opened bundled("[preset]\nModel-A = examples:ab\nModel-B = examples:b\n");
    CHECK_EQ(bundled.text("preset", "Model-A"), std::string("examples:ab"));
    CHECK(bundled.file->takenOver().empty());
    // "None" stays none; with one preset alone that one is taken.
    const Opened none("[preset]\nModel-A = examples:ab\nModel-B =\n");
    CHECK_EQ(none.text("preset", "Model-A"), std::string());
    const Opened alone("[preset]\nModel-A = /mine-a\n");
    // windows: ok, the setting's text as the file has it
    CHECK_EQ(alone.text("preset", "Model-A"), std::string("/mine-a"));
}
