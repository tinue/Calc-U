// The ROM lookup of Calc-U-1403 (RomPolicy::PerModel): an empty ROM folder
// leaves no model that can run, and the text names the models that need the
// same files as one group with every file; a GUI's text names only the model
// it draws; the harness does not start on it.

#include <cstdlib>
#include <memory>
#include <string>

#include "HarnessProduct.hpp"
#include "Product1403.hpp"
#include "TempFolder.hpp"
#include "TestHarness.hpp"
#include "harness/Run.hpp"

namespace {
const char* const kFiles[] = {"PC1403-INTROM.bin", "PC1403-BANK08.bin", "PC1403-BANK09.bin", "PC1403-BANK0A.bin",
                              "PC1403-BANK0B.bin"};
bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
} // namespace

TEST(rom_lookup_empty_folder_runs_no_model) {
    calcu::testing::TempFolder empty("calcu1403-no-roms");
    const calcu::roms::LookupResult r = c1403::lookUpRoms(calcu::roms::DirectoryBundle(empty.path()));
    CHECK(!r.ok());
    CHECK(r.set == nullptr);
    CHECK(r.runnable.models().empty());
    CHECK(r.missing.policy == calcu::roms::RomPolicy::PerModel);
    std::string files;
    for (const char* f : kFiles) files += std::string("  ") + f + "  missing\n";
    const std::string tail = "\nLooked in: " + empty.path().string() +
                             "\nIn a local build, run the product's roms/fetch_roms.sh\nto fetch them, then build again.";
    CHECK_EQ(calcu::roms::describe(r.missing, {"Calc-U-1403", {}}),
             "Calc-U-1403 cannot start: no model has all its ROM files.\n\nThe PC-1403H and the PC-1403 need:\n" + files +
                 tail);
    // A GUI draws the PC-1403H only.
    const auto gui = [](const calcu::machine::ModelId& m) { return m.value == "PC-1403H"; };
    CHECK_EQ(calcu::roms::describe(r.missing, {"Calc-U-1403", gui}),
             "Calc-U-1403 cannot start: no model has all its ROM files.\n\nThe PC-1403H needs:\n" + files + tail);
}

#ifndef _WIN32
TEST(rom_lookup_harness_without_roms_does_not_start) {
    calcu::testing::TempFolder empty("calcu1403-no-roms");
    const char* before = std::getenv("CALCU1403_ROMS_DIR");
    const std::string kept = before ? before : "";
    ::setenv("CALCU1403_ROMS_DIR", empty.path().string().c_str(), 1);
    std::unique_ptr<calcu::harness::HarnessProduct> product = c1403::makeHarnessProduct();
    std::string error;
    auto server = calcu::harness::Server::start(*product, {}, &error);
    if (before) ::setenv("CALCU1403_ROMS_DIR", kept.c_str(), 1);
    else ::unsetenv("CALCU1403_ROMS_DIR");
    CHECK(server == nullptr);
    CHECK(has(error, "Calc-U-1403 cannot start: no model has all its ROM files."));
    CHECK(has(error, "The PC-1403H and the PC-1403 need:\n  PC1403-INTROM.bin  missing\n"));
}
#endif
