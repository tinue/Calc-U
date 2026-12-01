// files/HostFolder: a host folder as an 8.3 machine's drive (the names, the
// case rule, the attributes, the whole-file write).
#include "TempFolder.hpp"
#include "TestHarness.hpp"
#include "files/Files.hpp"
#include "files/HostFolder.hpp"

#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

using namespace calcu::files;
using calcu::testing::TempFolder;

namespace {

bool lettersDigits(char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c != '\0' && std::strchr("-_", c)); }

std::vector<std::string> names(const std::vector<HostFolderEntry>& es) {
    std::vector<std::string> out;
    for (const auto& e : es) out.push_back(e.shortName);
    return out;
}

} // namespace

TEST(host_folder_short_names) {
    CHECK_EQ(shortName("prog.bas", lettersDigits), std::string("PROG    BAS"));
    CHECK_EQ(shortName("A", lettersDigits), std::string("A          "));
    CHECK(shortName("toolongname.bas", lettersDigits).empty());
    CHECK(shortName("a.long", lettersDigits).empty());
    CHECK(shortName("a.b.c", lettersDigits).empty());
    CHECK(shortName(".hidden", lettersDigits).empty());
    CHECK(shortName("sp ace.txt", lettersDigits).empty());
    CHECK_EQ(hostNameOf("PROG    BAS"), std::string("PROG.BAS"));
    CHECK_EQ(hostNameOf("README     "), std::string("README"));
    CHECK(shortNameMatches("P???    BAS", "PROG    BAS"));
    CHECK(!shortNameMatches("P???    TXT", "PROG    BAS"));
}

TEST(host_folder_listing_case_and_visibility) {
    TempFolder t("host-folder-listing");
    t.write("b.txt", "b");
    t.write("A.BAS", "a");
    t.write("long-file-name.txt", "x");
    t.write(".dot", "x");
    std::filesystem::create_directories(t.path() / "SUB");
    CHECK(names(hostFolderListing(t.path(), lettersDigits)) == (std::vector<std::string>{"A       BAS", "B       TXT"}));
    CHECK(names(hostFolderListing(t.path(), lettersDigits, true)) == (std::vector<std::string>{"SUB        "}));
    const std::string pattern = "????????TXT";
    CHECK(names(hostFolderListing(t.path(), lettersDigits, false, &pattern)) == (std::vector<std::string>{"B       TXT"}));
}

TEST(host_folder_protect_and_free_space) {
    TempFolder t("host-folder-protect");
    t.write("P.BAS", "p");
    const auto path = t.path() / "P.BAS";
    std::error_code ec;
    setProtected(path, true, ec);
    CHECK(!ec);
    auto es = hostFolderListing(t.path(), lettersDigits);
    CHECK(es.size() == 1 && es[0].isProtected && es[0].size == 1);
    setProtected(path, false, ec);
    es = hostFolderListing(t.path(), lettersDigits);
    CHECK(es.size() == 1 && !es[0].isProtected);
    CHECK(freeBytes(t.path()) > 0);
}

TEST(host_folder_whole_file_write) {
    TempFolder t("host-folder-write");
    const auto path = t.path() / "OUT.TXT";
    std::string problem;
    CHECK(writeWholeFile(path, {'H', 'I'}, &problem));
    CHECK(readWhole<std::string>(path, nullptr).value_or("") == "HI");
    CHECK(writeWholeFile(path, {'X'}, &problem));
    CHECK(readWhole<std::string>(path, nullptr).value_or("") == "X");
    // Nothing but the file is left behind.
    CHECK(names(hostFolderListing(t.path(), lettersDigits)) == (std::vector<std::string>{"OUT     TXT"}));
    int count = 0;
    for ([[maybe_unused]] const auto& e : std::filesystem::directory_iterator(t.path())) ++count;
    CHECK_EQ(count, 1);
}
