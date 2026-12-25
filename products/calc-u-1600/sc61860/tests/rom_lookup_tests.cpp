// The ROM lookup of the SC61860 models (RomPolicy::PerModel): an empty ROM folder
// leaves no model that can run, and the text names the models that need the
// same files as one group with every file; the harness does not start on it. Without the PC-1401's
// files the PC-1403H and PC-1403 still run.

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include "HarnessRun1403.hpp"
#include "TempFolder.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "app/HarnessProduct.hpp"
#include "harness/Run.hpp"

namespace {
const char* const kFiles[] = {"PC1403-INTROM.bin", "PC1403-BANK08.bin", "PC1403-BANK09.bin", "PC1403-BANK0A.bin",
                              "PC1403-BANK0B.bin"};
const char* const kPc1401Files[] = {"PC1401-CPU.bin", "PC1401-BASIC.bin"};
const char* const kPc1421Files[] = {"PC1421-CPU.bin", "PC1421-BASIC.bin"};
const char* const kPc1360Files[] = {"PC1360-CPU.bin",   "PC1360-BANK0.bin", "PC1360-BANK1.bin",
                                    "PC1360-BANK2.bin", "PC1360-BANK3.bin", "PC1360-BANK4.bin",
                                    "PC1360-BANK5.bin", "PC1360-BANK6.bin", "PC1360-BANK7.bin"};
const char* const kPc1360V2Files[] = {"PC1360-CPU.bin",     "PC1360-BANK6.bin",   "PC1360V2-BANK0.bin",
                                      "PC1360V2-BANK1.bin", "PC1360V2-BANK2.bin", "PC1360V2-BANK3.bin",
                                      "PC1360V2-BANK4.bin", "PC1360V2-BANK5.bin", "PC1360V2-BANK7.bin"};
const char* const kPc1261Files[] = {"PC1261-CPU.bin", "PC1261-BASIC.bin"};
const char* const kPc1460Files[] = {"PC1460-INTROM.bin", "PC1460-BANK00.bin", "PC1460-BANK01.bin",
                                    "PC1460-BANK02.bin", "PC1460-BANK03.bin"};
const char* const kPc1475Files[] = {"PC1475-CPU.bin",   "PC1475-BANK0.bin", "PC1475-BANK1.bin",
                                    "PC1475-BANK2.bin", "PC1475-BANK3.bin", "PC1475-BANK4.bin",
                                    "PC1475-BANK5.bin", "PC1475-BANK6.bin", "PC1475-BANK7.bin"};
const char* const kPc1350Files[] = {"PC1350-CPU.bin", "PC1350-BASIC.bin"};
const char* const kPc1350V0Files[] = {"PC1350-CPU.bin", "PC1350V0-BASIC.bin"};
using c1403::test::has;
} // namespace

TEST(rom_lookup_empty_folder_runs_no_model) {
    calcu::testing::TempFolder empty("calcu1403-no-roms");
    const calcu::roms::LookupResult r = c1403::test::lookUpRoms(calcu::roms::DirectoryBundle(empty.path()));
    CHECK(!r.ok());
    CHECK(r.set == nullptr);
    CHECK(r.missing.runs.empty());
    CHECK(r.missing.policy == calcu::roms::RomPolicy::PerModel);
    std::string files, pc1401Files, pc1421Files, pc1360Files, pc1360V2Files, pc1261Files, pc1460Files, pc1350Files, pc1350V0Files, pc1475Files;
    for (const char* f : kFiles) files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1401Files) pc1401Files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1421Files) pc1421Files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1360Files) pc1360Files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1360V2Files) pc1360V2Files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1261Files) pc1261Files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1460Files) pc1460Files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1350Files) pc1350Files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1350V0Files) pc1350V0Files += std::string("  ") + f + "  missing\n";
    for (const char* f : kPc1475Files) pc1475Files += std::string("  ") + f + "  missing\n";
    const std::string tail = "\nLooked in: " + empty.path().string() +
                             "\nIn a local build, run the product's roms/fetch_roms.sh\nto fetch them, then build again.";
    const std::string text =
        "Calc-U-1600 cannot start: no model has all its ROM files.\n\nThe PC-1403H and the PC-1403 need:\n" + files +
        "\nThe PC-1401 and the PC-1402 need:\n" + pc1401Files + "\nThe PC-1421 needs:\n" + pc1421Files + "\nThe PC-1360 (variant 5) needs:\n" + pc1360Files +
        "\nThe PC-1360 (variant 2) needs:\n" + pc1360V2Files +
        "\nThe PC-1261 needs:\n" + pc1261Files +
        "\nThe PC-1460 needs:\n" + pc1460Files +
        "\nThe PC-1350 (variant 1) and the PC-1350J (variant 1) need:\n" + pc1350Files +
        "\nThe PC-1350 (variant 0) and the PC-1350J (variant 0) need:\n" + pc1350V0Files +
        "\nThe PC-1475 needs:\n" + pc1475Files + tail;
    CHECK_EQ(calcu::roms::describe(r.missing, {"Calc-U-1600", {}}), text);
}

#ifndef _WIN32
TEST(rom_lookup_harness_without_roms_does_not_start) {
    calcu::testing::TempFolder empty("calcu1403-no-roms");
    const char* before = std::getenv("CALCU1600_ROMS_DIR");
    const std::string kept = before ? before : "";
    ::setenv("CALCU1600_ROMS_DIR", empty.path().string().c_str(), 1);
    std::unique_ptr<calcu::harness::HarnessProduct> product = cu1600::makeHarnessProduct();
    std::string error;
    auto server = calcu::harness::Server::start(*product, {}, &error);
    if (before) ::setenv("CALCU1600_ROMS_DIR", kept.c_str(), 1);
    else ::unsetenv("CALCU1600_ROMS_DIR");
    CHECK(server == nullptr);
    CHECK(has(error, "Calc-U-1600 cannot start: no model has all its ROM files."));
    CHECK(has(error, "The PC-1403H and the PC-1403 need:\n  PC1403-INTROM.bin  missing\n"));
}
#endif

TEST(rom_lookup_without_the_pc1401_files_runs_the_pc1403) {
    SKIP_UNLESS(std::filesystem::exists(std::filesystem::path("roms") / kFiles[0]), c1403::test::kNoRoms);
    calcu::testing::TempFolder folder("calcu1403-only-1403-roms");
    for (const char* f : kFiles) std::filesystem::copy_file(std::filesystem::path("roms") / f, folder.path() / f);
    const calcu::roms::LookupResult r = c1403::test::lookUpRoms(calcu::roms::DirectoryBundle(folder.path()));
    CHECK(r.ok());
    const std::string text = calcu::roms::describe(r.missing, {"Calc-U-1600", {}});
    CHECK(has(text, "PC-1401 and the PC-1402"));
    CHECK(has(text, "PC1401-CPU.bin  missing"));
    CHECK(!has(text, "PC1403-INTROM.bin"));
}
