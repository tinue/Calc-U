// The ROM lookup's checks and its message.
#include "TestHarness.hpp"
#include "TestRomFiles.hpp"

using namespace calcu::roms;
using namespace calcu::roms::test;

namespace {
struct Fixture {
    FullSet set = fullSet(testCatalogue());
    TempFolder folder;
    TestTextReader reader;
    Fixture() { writeFullSet(folder, set); }
    LookupResult look(RomPolicy policy = RomPolicy::AllOrNothing) const {
        return lookUp(set, DirectoryBundle(folder.path()), &reader, policy);
    }
};
} // namespace

TEST(lookup_binary_checked_by_byte_size) {
    Fixture f;
    CHECK(f.look().ok());
    f.folder.write("test-seg.rom", std::string(2047, 'x'));
    auto r = f.look();
    CHECK(!r.ok());
    const FileProblem* p = problemOf(r.missing, "test-seg.rom");
    CHECK(p && p->problem == Problem::WrongAmount);
    CHECK(p && p->detail.find("2047 bytes") != std::string::npos);
    f.folder.write("test-seg.rom", std::string(2049, 'x'));
    CHECK(!f.look().ok());
}

TEST(lookup_text_checked_by_reader_amount) {
    Fixture f;
    f.folder.write("test-dot-font.txt", fontText("\n", 63));
    auto r = f.look();
    CHECK(!r.ok());
    const FileProblem* p = problemOf(r.missing, "test-dot-font.txt");
    CHECK(p && p->problem == Problem::WrongAmount);
    CHECK(p && p->detail.find("63 rows") != std::string::npos);
    // The size in bytes does not count for a text file: more blank lines, same rows.
    f.folder.write("test-dot-font.txt", fontText("\n\n\n"));
    CHECK(f.look().ok());
    // What the reader cannot read is bad, too.
    f.folder.write("test-dot-font.txt", fontText() + "bad\n");
    r = f.look();
    CHECK(problemOf(r.missing, "test-dot-font.txt") &&
          problemOf(r.missing, "test-dot-font.txt")->problem == Problem::Unreadable);
    // A text entry without a reader is a problem of that file, not a crash.
    f.folder.write("test-dot-font.txt", fontText());
    r = lookUp(f.set, DirectoryBundle(f.folder.path()), nullptr, RomPolicy::AllOrNothing);
    CHECK(!r.ok());
    CHECK_EQ(r.missing.files.size(), std::size_t{1});
    CHECK(problemOf(r.missing, "test-dot-font.txt"));
}

TEST(lookup_product_set_checks_run_after_file_checks) {
    Fixture f;
    f.reader.rejectSet = true;
    f.folder.remove("test-seg.rom");
    auto r = f.look();
    CHECK(!r.ok());
    CHECK_EQ(f.reader.checkSetCalls, 0);   // a file failed: no set check
    f.folder.write("test-seg.rom", std::string(2048, 'x'));
    r = f.look();
    CHECK_EQ(f.reader.checkSetCalls, 1);
    CHECK(!r.ok());
    CHECK_EQ(r.missing.files.size(), std::size_t{1});
    CHECK(r.missing.files[0].problem == Problem::ProductCheck);
    CHECK(!r.missing.files[0].neededBy.empty());   // filled from the full set
    f.reader.rejectSet = false;
    CHECK(f.look().ok());
}

TEST(lookup_md5_is_not_checked_at_start) {
    Fixture f;
    // Right amount, other bytes: the md5 differs, and the start passes (fetch_roms.sh checks it).
    f.folder.write("test-seg.rom", std::string(2048, 'y'));
    f.folder.write("test-dot-font.txt", fontText("\n") + "\n");
    auto r = f.look();
    CHECK(r.ok());
    CHECK_EQ(int(r.set->bytes("test-seg.rom")->front()), int('y'));
}

TEST(lookup_every_missing_or_bad_file_named_and_no_set) {
    Fixture f;
    f.folder.remove("test-seg.rom");
    f.folder.remove("test-module-8k.rom");
    f.folder.write("test-dot-v1.rom", "short");
    auto r = f.look();
    CHECK(!r.ok());
    CHECK(r.set == nullptr);
    CHECK_EQ(r.missing.files.size(), std::size_t{3});   // it does not stop at the first
    CHECK(problemOf(r.missing, "test-seg.rom") && problemOf(r.missing, "test-seg.rom")->problem == Problem::Missing);
    CHECK(problemOf(r.missing, "test-module-8k.rom") &&
          problemOf(r.missing, "test-module-8k.rom")->problem == Problem::Missing);
    CHECK(problemOf(r.missing, "test-dot-v1.rom") &&
          problemOf(r.missing, "test-dot-v1.rom")->problem == Problem::WrongAmount);
    CHECK_EQ(r.missing.where, f.folder.path().string());
    const std::string text = describe(r.missing);
    for (const char* name : {"test-seg.rom", "test-module-8k.rom", "test-dot-v1.rom"})
        CHECK(text.find(name) != std::string::npos);
    CHECK(text.find("test-dot-v2.rom") == std::string::npos);   // a good file is not named
}

TEST(lookup_message_says_full_set_needed_and_offers_nothing_else) {
    Fixture f;
    f.folder.remove("test-dot-font.txt");
    const std::string text = describe(f.look().missing);
    CHECK(text.find("1 ROM file is missing or bad") != std::string::npos);
    CHECK(text.find("test-dot-font.txt: missing; needed by test-dot (variant V2)") != std::string::npos);
    CHECK(text.find("The full set of ROM files is needed") != std::string::npos);
    CHECK(text.find("fetch_roms.sh") != std::string::npos);
    CHECK(text.find(f.folder.path().string()) != std::string::npos);
    // Nothing else is offered: no other folder, no own dumps, no start without them.
    for (const char* other : {"Choose", "folder of your own", "Continue", "Check again", "Start without", "Continue without"})
        CHECK(text.find(other) == std::string::npos);
}

TEST(lookup_harness_text_names_the_files) {
    // The text the harness ends with: describe() names every file.
    Fixture f;
    f.folder.remove("test-module-4k.rom");
    f.folder.remove("test-module-8k.rom");
    const std::string text = describe(f.look().missing);
    CHECK(text.find("2 ROM files are missing or bad") != std::string::npos);
    CHECK(text.find("test-module-4k.rom: missing; needed by test-module (variant 4k)") != std::string::npos);
    CHECK(text.find("test-module-8k.rom: missing; needed by test-module (variant 8k)") != std::string::npos);
}

TEST(lookup_file_of_two_entries_is_named_once_in_the_message) {
    const FullSet set = fullSet(catalogueWithSharedFile());
    TempFolder folder;
    writeFullSet(folder, set);
    folder.remove("test-module-8k.rom");
    TestTextReader reader;
    auto r = lookUp(set, DirectoryBundle(folder.path()), &reader, RomPolicy::AllOrNothing);
    CHECK_EQ(r.missing.files.size(), std::size_t{1});
    const std::string text = describe(r.missing);
    CHECK_EQ(text.find("test-module-8k.rom"), text.rfind("test-module-8k.rom"));
    CHECK(text.find("needed by test-module (variant 8k), test-twin") != std::string::npos);
}

TEST(lookup_text_with_other_line_endings_checked_alike) {
    Fixture f;
    for (const char* eol : {"\n", "\r\n", "\r"}) {
        f.folder.write("test-dot-font.txt", fontText(eol));
        auto r = f.look();
        CHECK(r.ok());
        // The bytes reach the set unchanged.
        CHECK_EQ(r.set->bytes("test-dot-font.txt")->size(), fontText(eol).size());
    }
}

// ── The policies ─────────────────────────────────────────────────────────

TEST(lookup_all_or_nothing_runs_everything_or_nothing) {
    Fixture f;
    auto r = f.look();
    CHECK(r.ok());
    CHECK(r.runnable.users == f.set.users);   // every model, variant and peripheral
    CHECK(r.runnable.model(kSeg) && r.runnable.model(kDot, VariantId{"V2"}));
    f.folder.remove("test-dot-font.txt");
    r = f.look();
    CHECK(!r.ok());
    CHECK(r.runnable.users.empty());   // test-seg has its file, and does not run either
    CHECK(r.missing.runs.empty() && r.missing.cannotRun.empty());
    CHECK(describe(r.missing).find("The full set of ROM files is needed; no machine starts without it.") !=
          std::string::npos);
}

TEST(lookup_per_model_runs_the_models_with_their_files) {
    Fixture f;
    f.folder.remove("test-seg.rom");
    auto r = f.look(RomPolicy::PerModel);
    CHECK(r.ok());
    CHECK(r.set && r.set->bytes("test-seg.rom") == nullptr);   // a bad file is left out
    CHECK(r.set && r.set->bytes("test-dot-v1.rom") != nullptr);
    CHECK(!r.runnable.model(kSeg));
    CHECK(r.runnable.model(kDot) && r.runnable.model(kDot, VariantId{"V1"}) && r.runnable.model(kDot, VariantId{"V2"}));
    CHECK(r.runnable.models() == std::vector<ModelId>{kDot});
    CHECK(r.runnable.peripheral(kModule, VariantId{"4k"}) && r.runnable.peripheral(kPrinter, std::nullopt));
    CHECK_EQ(r.missing.files.size(), std::size_t{1});
    CHECK_EQ(r.missing.cannotRun.size(), std::size_t{1});
    CHECK(!r.missing.cannotRun.empty() && r.missing.cannotRun.front().who == (NeededBy{kSeg, std::nullopt}));
    CHECK(filesMissingFor(r.missing, kSeg, std::nullopt) == std::vector<std::string>{"test-seg.rom"});
    CHECK(filesMissingFor(r.missing, kDot, std::nullopt).empty());
}

TEST(lookup_per_model_a_variant_short_of_files) {
    Fixture f;
    f.folder.remove("test-dot-font.txt");
    auto r = f.look(RomPolicy::PerModel);
    CHECK(r.ok());
    CHECK(r.runnable.model(kDot));   // V1 runs
    CHECK(r.runnable.model(kDot, VariantId{"V1"}));
    CHECK(!r.runnable.model(kDot, VariantId{"V2"}));
    CHECK(filesMissingFor(r.missing, kDot, VariantId{"V2"}) == std::vector<std::string>{"test-dot-font.txt"});
    CHECK(filesMissingFor(r.missing, kDot, VariantId{"V1"}).empty());
    CHECK(r.missing.runs == (std::vector<ModelId>{kSeg, kDot}));
}

TEST(lookup_per_model_a_peripheral_short_of_files) {
    Fixture f;
    f.folder.remove("test-module-8k.rom");
    auto r = f.look(RomPolicy::PerModel);
    CHECK(r.ok());
    CHECK(r.runnable.peripheral(kModule, VariantId{"4k"}));
    CHECK(!r.runnable.peripheral(kModule, VariantId{"8k"}));
    CHECK(filesMissingFor(r.missing, kModule, VariantId{"8k"}) == std::vector<std::string>{"test-module-8k.rom"});
    CHECK(r.missing.cannotRun.empty());   // every model runs
    const std::string text = describe(r.missing);
    CHECK(text.find("Some ROM files are missing or bad; every model can run.\n\n"
                    "The test-module (variant 8k) needs:\n  test-module-8k.rom  missing\n\n") == 0);
}

TEST(lookup_per_model_product_checks_run_on_the_partial_set) {
    Fixture f;
    f.reader.rejectSet = true;   // rejects the set's first file
    f.folder.remove("test-seg.rom");
    auto r = f.look(RomPolicy::PerModel);
    CHECK_EQ(f.reader.checkSetCalls, 1);   // a file failed, the check runs all the same
    const FileProblem* p = problemOf(r.missing, "test-dot-v1.rom");
    CHECK(p && p->problem == Problem::ProductCheck && !p->neededBy.empty());
    CHECK(r.set && r.set->bytes("test-dot-v1.rom") == nullptr);   // it leaves the set
    CHECK(!r.runnable.model(kDot, VariantId{"V1"}));
    CHECK(r.runnable.model(kDot, VariantId{"V2"}));
    CHECK(r.runnable.models() == std::vector<ModelId>{kDot});
}

TEST(lookup_per_model_texts) {
    Fixture f;
    f.folder.remove("test-seg.rom");
    std::string text = describe(f.look(RomPolicy::PerModel).missing);
    CHECK_EQ(text, "Some ROM files are missing or bad; the test-dot can run.\n\n"
                   "The test-seg needs:\n"
                   "  test-seg.rom  missing\n\n"
                   "Looked in: " + f.folder.path().string() + "\n"
                   "In a local build, run the product's roms/fetch_roms.sh\n"
                   "to fetch them, then build again.");

    f.folder.remove("test-dot-v1.rom");
    f.folder.remove("test-dot-v2.rom");
    auto r = f.look(RomPolicy::PerModel);
    CHECK(!r.ok());
    CHECK(r.set == nullptr && r.runnable.users.empty());   // no model: a peripheral does not run either
    text = describe(r.missing, {"Test-Product", {}});
    CHECK(text.find("Test-Product cannot start: no model has all its ROM files.\n\n"
                    "The test-seg needs:\n  test-seg.rom  missing\n\n"
                    "The test-dot (variant V1) needs:\n  test-dot-v1.rom  missing\n\n"
                    "The test-dot (variant V2) needs:\n  test-dot-v2.rom  missing\n\n"
                    "Looked in: ") == 0);
    // A host that does not show the test-seg does not name it.
    text = describe(r.missing, {"Test-Product", [](const ModelId& m) { return m != kSeg; }});
    CHECK(text.find("test-seg") == std::string::npos);
    CHECK(text.find("The test-dot (variant V1) needs:") != std::string::npos);
}

TEST(lookup_per_model_who_needs_the_same_files_is_one_group) {
    const FullSet set = fullSet(catalogueWithSharedFile());
    TempFolder folder;
    writeFullSet(folder, set);
    folder.remove("test-module-8k.rom");
    TestTextReader reader;
    auto r = lookUp(set, DirectoryBundle(folder.path()), &reader, RomPolicy::PerModel);
    const std::string text = describe(r.missing);
    CHECK(text.find("Some ROM files are missing or bad; every model can run.\n\n"
                    "The test-module (variant 8k) and the test-twin need:\n"
                    "  test-module-8k.rom  missing\n\n") == 0);
}

TEST(lookup_per_model_problem_words_and_details) {
    Fixture f;
    f.folder.write("test-seg.rom", std::string(3, 'x'));
    const std::string text = describe(f.look(RomPolicy::PerModel).missing);
    CHECK(text.find("  test-seg.rom  wrong size (3 bytes, expected ") != std::string::npos);
}
