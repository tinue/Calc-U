// The ROM lookup of the SC61860 models (RomPolicy::PerModel): an empty ROM folder
// leaves no model that can run, and the text names the models that need the
// same files as one group with every file; the harness does not start on it. Without the PC-1401's
// files the PC-1403H and PC-1403 still run.

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "HarnessRun1403.hpp"
#include "TempFolder.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "app/HarnessProduct.hpp"
#include "harness/Run.hpp"

namespace {
const char* const kFiles[] = {"PC1403-INTROM.bin", "PC1403-BANK08.bin", "PC1403-BANK09.bin", "PC1403-BANK0A.bin",
                              "PC1403-BANK0B.bin"};
using c1403::test::has;
} // namespace

TEST(rom_lookup_empty_folder_runs_no_model) {
    calcu::testing::TempFolder empty("calcu1403-no-roms");
    const calcu::roms::LookupResult r = c1403::test::lookUpRoms(calcu::roms::DirectoryBundle(empty.path()));
    CHECK(!r.ok());
    CHECK(r.set == nullptr);
    CHECK(r.missing.runs.empty());
    CHECK(r.missing.policy == calcu::roms::RomPolicy::PerModel);
    const std::string text = calcu::roms::describe(r.missing, {"Calc-U-1600", {}});
    std::string files;
    for (const char* f : kFiles) files += std::string("  ") + f + "  missing\n";
    CHECK_EQ(text.substr(0, text.find("\n\nThe PC-1401 ")),
             "Calc-U-1600 cannot start: no model has all its ROM files.\n\nThe PC-1403H and the PC-1403 need:\n" +
                 files.substr(0, files.size() - 1));
    const std::string tail = "\nLooked in: " + empty.path().string() +
                             "\nIn a local build, run the product's roms/fetch_roms.sh\nto fetch them, then build again.";
    CHECK(text.size() > tail.size() && text.substr(text.size() - tail.size()) == tail);
    // Every version of every model is named in a paragraph with each of its files.
    std::vector<std::string> paragraphs;
    for (std::size_t from = 0, to; from != std::string::npos; from = to == std::string::npos ? to : to + 2) {
        to = text.find("\n\n", from);
        paragraphs.push_back(text.substr(from, to - from) + "\n");
    }
    for (const c1403::Model1403& m : c1403::models()) {
        if (!m.gui) continue;   // the lookup is the GUIs' catalogue's
        for (const calcu::machine::VariantDescriptor& v : *m.roms) {
            const std::string name =
                std::string("The ") + m.id + (m.roms->size() > 1 ? " (variant " + v.id.value + ") " : " ");
            const std::string later = "the" + name.substr(3);
            const bool told = std::any_of(paragraphs.begin(), paragraphs.end(), [&](const std::string& p) {
                return (p.find(name) != std::string::npos || p.find(later) != std::string::npos) &&
                       std::all_of(v.roms.begin(), v.roms.end(), [&](const calcu::machine::RomEntry& e) {
                           return p.find("\n  " + e.fileName + "  missing\n") != std::string::npos;
                       });
            });
            if (!told) CHECK_EQ(name, std::string("in a paragraph with all its files"));
        }
    }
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
