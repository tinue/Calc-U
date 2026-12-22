// The preset list from the bundle file.
#include "PresetRig.hpp"
#include "TestHarness.hpp"
#include <filesystem>

using namespace calcu::presets;
using namespace calcu::presets::test;

namespace {
const std::filesystem::path kBundle = std::filesystem::path(CALCU_PRESET_FIXTURES) / "bundle";

std::vector<PresetListEntry> listOf(Rig& r) {
    const auto reply = r.ask("preset-list");
    const auto* l = calcu::sessions::payloadAs<PresetListReply>(reply.result);
    return l ? l->entries : std::vector<PresetListEntry>{};
}

const char* const kHead = "format: example-bundle\nformat-version: 1\n";
} // namespace

TEST(bundle_order_groups_startup_files) {
    const DirectoryPresetBundle b(kBundle);
    const auto read = readBundleFile(b);
    const auto* entries = std::get_if<std::vector<BundleEntry>>(&read);
    CHECK(entries && entries->size() == 5);
    if (!entries || entries->size() != 5) return;
    CHECK((*entries)[0].preset == "startup/seg.test-seg" && (*entries)[0].startup);
    CHECK((*entries)[1].preset == "startup/dot.test-dot" && (*entries)[1].startup);
    CHECK((*entries)[2].preset == "basic/count.test-seg" && (*entries)[2].group == "Basic");
    CHECK((*entries)[2].files == std::vector<std::string>{"basic/count.bin"});
    CHECK((*entries)[3].preset == "basic/plain.test-seg" && (*entries)[3].group == "Basic");
    CHECK((*entries)[4].preset == "letters/abc.test-dot" && (*entries)[4].group == "Letters");
    // Unknown keys are refused, as in every format.
    calcu::testing::TempFolder t("calcu-bundle");
    t.write("bundle.yaml", std::string(kHead) + "startup: []\ngroups: []\nextra: 1\n");
    CHECK(hasLine({std::get<ReadError>(readBundleFile(DirectoryPresetBundle(t.path()))).message}, "Unknown key extra."));
}

TEST(check_bundle_finds_missing_and_unlisted_files) {
    Reading rd;
    CHECK(checkBundle(DirectoryPresetBundle(kBundle), rd.setup()).empty());
    calcu::testing::TempFolder t("calcu-bundle");
    t.write("a.test-seg", header() + "test-memory: { at: 0, file: data/a.bin }\n");
    t.write("data/a.bin", "\x01");
    t.write("b.test-seg", header());
    t.write("bundle.yaml", std::string(kHead) +
                               "startup:\n  - preset: { file: b.test-seg }\n"
                               "groups:\n  - group: G\n    examples:\n"
                               "      - preset: { file: a.test-seg }\n"            // names data/a.bin, not listed
                               "      - preset: { file: b.test-seg }\n"            // listed twice
                               "      - preset: { file: c.test-seg }\n"            // missing
                               "        files:\n          - { file: c.bin }\n");   // missing
    const auto problems = checkBundle(DirectoryPresetBundle(t.path()), rd.setup());
    CHECK(hasLine(problems, "examples:a.test-seg names examples:data/a.bin, which is not listed with it."));
    CHECK(hasLine(problems, "examples:b.test-seg is listed more than once."));
    CHECK(hasLine(problems, "The listed preset examples:c.test-seg is missing."));
    CHECK(hasLine(problems, "The listed file examples:c.bin is missing."));
    t.write("bundle.yaml", std::string(kHead) + "startup:\n  - preset: { file: ../outside.test-seg }\ngroups: []\n");
    CHECK(hasLine(checkBundle(DirectoryPresetBundle(t.path()), rd.setup()), "leaves the bundle"));
}

TEST(entries_with_bundle_path_model_name_description_kind_group) {
    const DirectoryPresetBundle b(kBundle);
    RigOptions o;
    o.bundle = &b;
    Rig r(o);
    const auto l = listOf(r);
    CHECK_EQ(l.size(), std::size_t(5));
    if (l.size() != 5) return;
    CHECK_EQ(l[0].bundlePath, std::string("examples:startup/seg.test-seg"));
    CHECK(l[0].models == std::vector{mt::kSeg} && l[0].name == "Seg default" && l[0].description == "test-seg with the printer");
    CHECK(l[0].kind == PresetListEntry::Kind::Startup && l[0].group.empty());
    CHECK(l[1].models == std::vector{mt::kDot} && l[1].name == "dot");   // the file stem without preset-name
    CHECK(l[2].kind == PresetListEntry::Kind::Example && l[2].group == "Basic" && l[2].name == "Count");
    CHECK(l[2].files == std::vector<std::string>{"basic/count.bin"});
    CHECK(l[4].group == "Letters" && l[4].name == "ABC" && l[4].description == "Types abc");
    // The reply as a value (translating hosts).
    const auto v = r.ask("preset-list").result->toValue();
    CHECK(v.find("entries") && v.find("entries")->elements()->size() == 5);
}

// A group's `family:`: the models its examples are shown for.
TEST(group_for_a_family) {
    calcu::testing::TempFolder t("calcu-bundle");
    t.write("a.test-seg", header());
    t.write("b.test-seg", header());
    const auto bundle = [&](const std::string& family) {
        t.write("bundle.yaml", std::string(kHead) + "startup: []\ngroups:\n  - group: G\n" + family +
                                   "    examples:\n      - preset: { file: a.test-seg }\n"
                                   "  - group: All\n    examples:\n      - preset: { file: b.test-seg }\n");
    };
    const DirectoryPresetBundle b(t.path());
    Reading rd;
    RigOptions o;
    o.bundle = &b;
    bundle("    family: TEST-SEG\n");
    CHECK(checkBundle(b, rd.setup()).empty());
    {
        Rig r(o);
        const auto l = listOf(r);
        CHECK(l.size() == 2 && l[0].shownFor == std::vector{mt::kSeg} && l[1].shownFor.empty());
        const auto v = r.ask("preset-list").result->toValue();
        const auto* shown = v.find("entries")->elements()->front().find("shownFor");
        CHECK(shown && shown->elements() && shown->elements()->size() == 1);
    }
    bundle("    family: test-dot\n");
    CHECK(hasLine(checkBundle(b, rd.setup()),
                  "examples:a.test-seg is for the test-seg, which is not of its group's family (test-dot)."));
    bundle("    family: TI-1\n");
    CHECK(hasLine(checkBundle(b, rd.setup()), "is in a group for the family of TI-1, which is no model."));
    Rig r(o);
    CHECK_EQ(listOf(r).size(), std::size_t(1));   // left out, the others stay
    bundle("    families: test-seg\n");
    CHECK(hasLine(checkBundle(b, rd.setup()), "A group has group:, examples:"));
}

TEST(header_only_entry_naming_missing_file_listed) {
    calcu::testing::TempFolder t("calcu-bundle");
    t.write("a.test-seg", header() + "preset-name: Needs a file\ntest-memory: { at: 0, file: gone.bin }\n");
    t.write("bundle.yaml", std::string(kHead) + "startup: []\ngroups:\n  - group: G\n    examples:\n"
                                                "      - preset: { file: a.test-seg }\n");
    const DirectoryPresetBundle b(t.path());
    RigOptions o;
    o.bundle = &b;
    Rig r(o);
    const auto l = listOf(r);
    CHECK(l.size() == 1 && l[0].name == "Needs a file");
}

TEST(bundle_path_in_load_and_startup_setting) {
    const DirectoryPresetBundle b(kBundle);
    RigOptions o;
    o.bundle = &b;
    o.settings = "[preset]\ntest-seg = examples:startup/seg.test-seg\n";
    Rig r(o);
    CHECK(r.done(r.startCall));
    bool printer = false;
    for (const auto& e : r.machine()->plugged().byPlace) printer = printer || e.peripheral == mt::kPrinter;
    CHECK(printer);   // the startup preset by its bundle path
    const auto& last = r.startupPart->control().lastBuild();
    CHECK(last && last->origin == calcu::startup::BuildOrigin::StartupPreset);
    // The load command; a file the bundled preset names is read from the bundle.
    const CallId c = r.send("load-preset", Value::object({{"ref", "examples:basic/count.test-seg"}}));
    CHECK(r.done(c));
    CHECK(r.machine()->memory()->bytes[0] == 7 && r.machine()->memory()->bytes[1] == 8);
    const CallId gone = r.send("load-preset", Value::object({{"ref", "examples:basic/none.test-seg"}}));
    CHECK(!r.done(gone) && hasLine({r.reason(gone)}, "There is no bundled preset examples:basic/none.test-seg."));
    const CallId out = r.send("load-preset", Value::object({{"ref", "examples:../bundle.yaml"}}));
    CHECK(!r.done(out));
}

TEST(missing_entry_left_out_and_logged) {
    calcu::testing::TempFolder t("calcu-bundle");
    t.write("good.test-seg", header());
    t.write("old.test-seg", "model: test-seg\n");   // its header cannot be read
    t.write("bundle.yaml", std::string(kHead) + "startup: []\ngroups:\n  - group: G\n    examples:\n"
                                                "      - preset: { file: gone.test-seg }\n"
                                                "      - preset: { file: old.test-seg }\n"
                                                "      - preset: { file: good.test-seg }\n");
    const DirectoryPresetBundle b(t.path());
    RigOptions o;
    o.bundle = &b;
    Rig r(o);
    r.appLog.clear();
    const auto l = listOf(r);
    CHECK(l.size() == 1 && l[0].bundlePath == "examples:good.test-seg");
    // How the app ran: the app log's, at warn; the calculator's log has none.
    CHECK(r.appLog.has(calcu::applog::AppLogLevel::Warn,
                       "The preset list leaves out examples:gone.test-seg: There is no bundled preset"));
    CHECK(r.appLog.has(calcu::applog::AppLogLevel::Warn, "The preset list leaves out examples:old.test-seg: "));
    CHECK(!hasLine(r.logLines(), "The preset list leaves out"));
    // The suite's check fails on it.
    Reading rd;
    CHECK(!checkBundle(b, rd.setup()).empty());
}
