// The ROM lookup of Calc-U-1403 (RomPolicy::PerModel): an empty ROM folder
// leaves no model that can run, and the text names every file and the model
// that lacks it; the harness does not start on it.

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
    const std::string text = calcu::roms::describe(r.missing);
    for (const char* f : kFiles) CHECK(has(text, std::string(f) + ": missing; needed by PC-1403H, PC-1403"));
    CHECK(has(text, "no model has them all"));
    CHECK(has(text, "  PC-1403H lacks "));
    CHECK(has(text, "  PC-1403 lacks "));
    CHECK(!has(text, "full set"));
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
    CHECK(has(error, "PC1403-INTROM.bin"));
    CHECK(has(error, "PC-1403H lacks"));
    CHECK(has(error, "PC-1403 lacks"));
}
#endif
