// The ROM versions of the PC-1360 (5 and 2) and the PC-1350 (1 and 0), on the
// real ROMs: each version runs its own files, told apart by what the ROMs do
// differently; version 2 of the PC-1360 with a listing, the CE-126P, the host
// drive, the CE-140F and the POWER switch; a change of the version keeps the card; a
// missing file takes away its version only. Skipped without roms/.

#include <filesystem>
#include <string>
#include <tuple>
#include <utility>

#include "HarnessRun1403.hpp"
#include "TempFolder.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "testing/Files.hpp"

namespace {

using c1403::test::command;
using c1403::test::has;
using c1403::test::mode;
using c1403::test::Run;
using calcu::machine::ModelId;
using calcu::machine::VariantId;

std::string variantOf(Run& r) {
    const auto v = r.machine() ? r.machine()->variant() : std::nullopt;
    return v ? v->value : std::string();
}

// `model` on ROM `version`, cold-booted with its largest card and ready for a command.
bool readyOn(Run& r, const char* model, const char* version) {
    CHECK_EQ(r.line(std::string("model ") + model), std::string("done\n"));
    CHECK_EQ(r.line(std::string("variant ") + version), std::string("done\n"));
    CHECK_EQ(r.line("attach slot-1 " + c1403::test::largestCard(model)), std::string("done\n"));
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    CHECK(r.done("wait"));
    if (const char* answer = c1403::modelOf(model)->coldStartAnswer) {
        CHECK(r.done(std::string("key ") + answer));
        CHECK(r.done("wait"));
    }
    return variantOf(r) == version;
}

bool haveVersions(const char* model) {
    const auto& set = c1403::test::roms().set;
    const auto* d = c1403::harnessCatalogue().model(ModelId{model});
    if (!set || !d) return false;
    for (const auto& v : d->variants)
        for (const auto& e : v.roms)
            if (!set->bytes(e.fileName)) return false;
    return true;
}

} // namespace

// Version 2 compares a string with a longer one that starts with it wrongly.
TEST(rom_versions_pc1360_each_runs_its_rom) {
    SKIP_UNLESS(haveVersions(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    for (const auto& [version, shown] : {std::pair{"5", " 1."}, std::pair{"2", " 0."}}) {
        Run r;
        if (!readyOn(r, c1403::kPc1360, version)) CHECK(false);
        CHECK(has(command(r, "A=(\"AB\"<\"ABC\")"), shown));
    }
}

// The byte at FFF0 of the BASIC ROM: 03 in version 1, CE in version 0.
TEST(rom_versions_pc1350_each_runs_its_rom) {
    SKIP_UNLESS(haveVersions(c1403::kPc1350), c1403::test::noRoms(c1403::kPc1350));
    for (const auto& [version, shown] : {std::pair{"1", " 3."}, std::pair{"0", " 206."}}) {
        Run r;
        if (!readyOn(r, c1403::kPc1350, version)) CHECK(false);
        CHECK(has(command(r, "PEEK &FFF0"), shown));
    }
}

TEST(rom_versions_pc1360_v2_program_printer_drives_and_power) {
    SKIP_UNLESS(haveVersions(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    calcu::testing::TempFolder tmp("c1360-v2");
    Run r;
    if (!readyOn(r, c1403::kPc1360, "2")) CHECK(false);
    CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    calcu::testing::writeText(tmp.str() + "/p.bas", "10 PRINT 7*6\n20 LPRINT \"HELLO\"\n");
    CHECK(r.done("open " + tmp.str() + "/p.bas"));
    // The POWER switch keeps the card, and asks nothing.
    CHECK(r.done("switch power off"));
    CHECK(r.done("wait 1s"));
    CHECK(r.done("switch power on"));
    CHECK(r.done("wait"));
    CHECK(!has(r.line("display-text"), "CLEAR"));
    CHECK(mode(r, "PRO"));
    CHECK(has(command(r, "LIST"), "10:PRINT 7*6"));
    CHECK(mode(r, "RUN"));
    CHECK(has(command(r, "RUN"), "42."));
    CHECK(r.done("key enter"));
    CHECK(r.done("wait"));
    CHECK(!has(command(r, "LLIST"), "ERROR"));
    r.line("wait 3s");
    const std::string paper = r.line("paper text");
    CHECK(has(paper, "HELLO\n"));
    CHECK(has(paper, "10:PRINT 7*6"));

    CHECK_EQ(r.line("host-drive " + tmp.str()), std::string("done\n"));
    CHECK(!has(command(r, "SAVE \"X:T\""), "ERROR"));
    CHECK(std::filesystem::exists(tmp.path() / "T.BAS"));
    CHECK(r.done("detach host-drive"));
    CHECK_EQ(r.line("attach disk-drive CE-140F"), std::string("done\n"));
    CHECK_EQ(r.line("floppy { name: Formatted }"), std::string("done\n"));
    CHECK(!has(command(r, "SAVE \"X:T\""), "ERROR"));
    CHECK(mode(r, "PRO"));
    command(r, "NEW");
    CHECK(mode(r, "RUN"));
    CHECK(!has(command(r, "LOAD \"X:T\""), "ERROR"));
    CHECK(has(command(r, "RUN"), "42."));
}

// The other version with the same card in its slot.
TEST(rom_versions_change_keeps_the_card) {
    SKIP_UNLESS(haveVersions(c1403::kPc1360), c1403::test::noRoms(c1403::kPc1360));
    Run r;
    if (!readyOn(r, c1403::kPc1360, "5")) CHECK(false);
    CHECK(mode(r, "PRO"));
    c1403::test::typeLines(r, {"10 PRINT 7*6"});
    CHECK_EQ(r.line("variant 2"), std::string("done\n"));
    CHECK_EQ(variantOf(r), std::string("2"));
    CHECK(has(r.line("capabilities"), "place slot-1 RAM-32K\n"));
    CHECK(r.done("wait"));   // its ROM sets the card up
    CHECK(mode(r, "PRO"));
    CHECK(has(command(r, "LIST"), "10:PRINT 7*6"));
}

TEST(rom_versions_by_preset) {
    SKIP_UNLESS(haveVersions(c1403::kPc1360) && haveVersions(c1403::kPc1350), c1403::test::noRoms(c1403::kPc1360));
    calcu::testing::TempFolder tmp("c1360-versions");
    Run r;
    for (const auto& [model, version, own] : {std::tuple{"PC-1360:2", "2", "PC-1360"}, std::tuple{"PC-1360", "5", "PC-1360"},
                                              std::tuple{"PC-1350:0", "0", "PC-1350"}, std::tuple{"PC-1350", "1", "PC-1350"}}) {
        const std::string file = tmp.str() + "/v.pc" + std::string(own).substr(3);
        calcu::testing::writeText(file, std::string("format-version: 2\nmodel: ") + model + "\n");
        CHECK_EQ(r.line("preset " + file), std::string("done\n"));
        CHECK_EQ(variantOf(r), std::string(version));
    }
    calcu::testing::writeText(tmp.str() + "/bad.pc1360", "format-version: 2\nmodel: PC-1360:3\n");
    CHECK(has(r.line("preset " + tmp.str() + "/bad.pc1360"), "its variants are 5, 2."));
}

// Without the files of version 2 or 0 the default version still runs.
TEST(rom_versions_missing_file_takes_its_version_only) {
    SKIP_UNLESS(haveVersions(c1403::kPc1360) && haveVersions(c1403::kPc1350), c1403::test::noRoms(c1403::kPc1360));
    calcu::testing::TempFolder folder("c1403-default-versions");
    for (const char* model : {c1403::kPc1360, c1403::kPc1350})
        for (const auto& e : c1403::harnessCatalogue().model(ModelId{model})->variants.front().roms)
            std::filesystem::copy_file(std::filesystem::path("roms") / e.fileName, folder.path() / e.fileName);
    const calcu::roms::LookupResult r = c1403::test::lookUpRoms(calcu::roms::DirectoryBundle(folder.path()), c1403::harnessCatalogue());
    CHECK(r.ok());
    CHECK(c1403::test::buildMachine(r, c1403::kPc1360) != nullptr);
    CHECK(c1403::test::buildMachine(r, c1403::kPc1350) != nullptr);
    CHECK(r.runnable.model(ModelId{c1403::kPc1360}, VariantId{"5"}));
    CHECK(!r.runnable.model(ModelId{c1403::kPc1360}, VariantId{"2"}));
    CHECK(r.runnable.model(ModelId{c1403::kPc1350}, VariantId{"1"}));
    CHECK(!r.runnable.model(ModelId{c1403::kPc1350}, VariantId{"0"}));
}
