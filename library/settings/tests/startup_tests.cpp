#include "TestHarness.hpp"
#include "settings/tests/TestProduct.hpp"
#include "settings/OpenFolders.hpp"
#include "settings/Startup.hpp"
#include <string>
#include <vector>

// The startup model and preset, and the folders file dialogs start in. The
// trace size is in settings_file_tests.cpp.

using namespace calcu::settings;
using namespace calcu::settings::test;

namespace {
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
