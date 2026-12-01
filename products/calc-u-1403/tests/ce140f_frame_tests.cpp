// The CE-140F's frames on a host folder, through the wire, with the
// computer's side of Ce140fComputer.hpp: what typing at the prompt does not
// reach cheaply (a file of several blocks, INPUT# into an array, a long
// listing, names the folder hides, a swap while a file is open).

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "Ce140f/Ce140fDrive.hpp"
#include "Ce140f/HostFolderVolume.hpp"
#include "Ce140fComputer.hpp"
#include "TestHarness.hpp"
#include "files/Files.hpp"
#include "testing/TempFolder.hpp"

using c1403::Ce140fDrive;
using c1403::test::Computer;
using calcu::testing::TempFolder;

namespace {

std::vector<std::uint8_t> name(const std::string& n) {   // "X:NNNNNNNN.EEE"
    return std::vector<std::uint8_t>(n.begin(), n.end());
}

std::vector<std::uint8_t> withName(std::uint8_t command, const std::string& n, std::vector<std::uint8_t> after = {}) {
    std::vector<std::uint8_t> f{command};
    const auto b = name(n);
    f.insert(f.end(), b.begin(), b.end());
    f.insert(f.end(), after.begin(), after.end());
    return f;
}

struct Rig {
    TempFolder folder{"c1403-ce140f-frames"};
    std::vector<std::string> log;
    Ce140fDrive drive{[this](const std::string& l) { log.push_back(l); }};
    Computer pc{drive.wire(), {}};
    Rig() { drive.insert(std::make_unique<c1403::HostFolderVolume>(folder.path())); }
};

std::uint8_t sum(std::uint8_t from, const std::vector<std::uint8_t>& b, std::size_t at, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) from = static_cast<std::uint8_t>(from + b[at + i]);
    return from;
}

} // namespace

// LOAD of a binary file of several blocks: 0E (type, size), sixteen 17s,
// then 0F: the rest in blocks of 256 counted from there, each with its sum
// (the first from the status on), the last one short, a closing status.
TEST(ce140f_frames_load_in_blocks) {
    Rig r;
    std::string file(16 + 600, '\0');
    file[0] = '\xFF';
    for (std::size_t i = 16; i < file.size(); ++i) file[i] = static_cast<char>(i * 7);
    r.folder.write("BIG.BAS", file);
    CHECK(r.pc.frame(withName(0x0E, "X:BIG     .BAS")) == std::optional<std::uint8_t>(0x00));
    const auto info = r.pc.recv(5);
    CHECK(info.size() == 5 && info[0] == 0x20 && info[1] == (616 & 0xFF) && info[2] == (616 >> 8) && info[3] == 0);
    CHECK_EQ(info[4], sum(0x00, info, 0, 4));
    for (int i = 0; i < 16; ++i) {
        CHECK(r.pc.frame({0x17, 0x01}) == std::optional<std::uint8_t>(0x00));
        const auto b = r.pc.recv(2);
        CHECK(b.size() == 2 && b[0] == static_cast<std::uint8_t>(file[static_cast<std::size_t>(i)]));
    }
    CHECK(r.pc.frame({0x0F, 0x00}) == std::optional<std::uint8_t>(0x00));
    const std::vector<std::uint8_t> data(file.begin() + 16, file.end());
    std::uint8_t from = 0x00;   // the first block's sum starts with the status
    for (std::size_t at = 0; at < data.size(); at += 256) {
        const std::size_t n = std::min<std::size_t>(256, data.size() - at);
        const auto block = r.pc.recv(n + 1);
        CHECK(block.size() == n + 1);
        CHECK(std::equal(block.begin(), block.begin() + static_cast<long>(n), data.begin() + static_cast<long>(at)));
        CHECK_EQ(block[n], sum(from, data, at, n));
        from = 0;
    }
    CHECK(r.pc.recvByte() == std::optional<std::uint8_t>(0x00));   // the closing status
}

// INPUT# A(*): the first element after the status, then one per FF, none
// after 00. Items: quotes keep commas, a line end and a comma part them.
TEST(ce140f_frames_input_array) {
    Rig r;
    r.folder.write("D.TXT", "\"A,B\",C\r\nD\r\n");
    CHECK(r.pc.frame(withName(0x03, "X:D       .TXT", {0x01, 0x02})) == std::optional<std::uint8_t>(0x00));
    CHECK(r.pc.frame({0x1F, 0x02}) == std::optional<std::uint8_t>(0x00));
    auto first = r.pc.recv(6);   // A,B 00 sum status
    CHECK(first == (std::vector<std::uint8_t>{'A', ',', 'B', 0x00, sum(0, {'A', ',', 'B'}, 0, 3), 0x00}));
    CHECK(r.pc.sendByte(0xFF));
    CHECK(r.pc.recv(4) == (std::vector<std::uint8_t>{'C', 0x00, 'C', 0x00}));
    CHECK(r.pc.sendByte(0xFF));
    CHECK(r.pc.recv(4) == (std::vector<std::uint8_t>{'D', 0x00, 'D', 0x00}));
    CHECK(r.pc.sendByte(0x00));
    // EOF: the rest is a line end.
    CHECK(r.pc.frame({0x1A, 0x02}) == std::optional<std::uint8_t>(0x01));
    CHECK(r.pc.frame({0x13, 0x02}) == std::optional<std::uint8_t>(Ce140fDrive::kPastEnd));
    CHECK(r.pc.frame({0x04, 0xFF}) == std::optional<std::uint8_t>(0x00));
}

// FILES lists at most 255 names; names with a space, katakana or a wildcard
// in them and files not 8.3 are not shown; a name typed in lower case finds
// the upper-case file.
TEST(ce140f_frames_listing) {
    Rig r;
    for (int i = 0; i < 300; ++i) r.folder.write("F" + std::to_string(i) + ".TXT", "x");
    r.folder.write("SP ACE.TXT", "x");
    r.folder.write("long-name.text", "x");
    CHECK(r.pc.frame(withName(0x05, "X:*       .*  ")) == std::optional<std::uint8_t>(0x00));
    const auto count = r.pc.recv(2);
    CHECK(count.size() == 2 && count[0] == 255);
    CHECK(r.pc.frame({0x06}) == std::optional<std::uint8_t>(0x00));
    const auto entry = r.pc.recv(16);
    CHECK(entry.size() == 16 && std::string(entry.begin() + 2, entry.begin() + 14) == "F0      .TXT" && entry[14] == 0);
    CHECK(r.pc.frame({0x07}) == std::optional<std::uint8_t>(Ce140fDrive::kNotFound));   // before the first
    CHECK(r.pc.frame(withName(0x05, "X:f1      .txt")) == std::optional<std::uint8_t>(0x00));
    CHECK(r.pc.recv(2)[0] == 1);
}

// A swap while a file is open for OUTPUT writes it to the folder it was
// opened on; the next command works on the new folder.
TEST(ce140f_frames_swap_writes_open_files) {
    Rig r;
    TempFolder other("c1403-ce140f-other");
    CHECK(r.pc.frame(withName(0x03, "X:OUT     .TXT", {0x02, 0x02})) == std::optional<std::uint8_t>(0x00));
    CHECK(r.pc.frame({0x15, 0x02}) == std::optional<std::uint8_t>(0x00));
    const std::vector<std::uint8_t> text{'H', 'I', 0x00};
    for (std::uint8_t b : text) CHECK(r.pc.sendByte(b));
    CHECK(r.pc.sendByte(sum(0x00, text, 0, text.size())));
    CHECK(r.pc.recvByte() == std::optional<std::uint8_t>(0x00));
    r.drive.insert(std::make_unique<c1403::HostFolderVolume>(other.path()));
    CHECK_EQ(calcu::files::readText(r.folder.path() / "OUT.TXT").value_or(""), std::string("HI"));
    CHECK(r.pc.frame({0x15, 0x02}) == std::optional<std::uint8_t>(Ce140fDrive::kNotOpen));
    CHECK(!r.log.empty());   // the error, with its meaning
}

// No disk: every command answers "no disk"; a CLOSE of all is fine.
TEST(ce140f_frames_no_disk) {
    Rig r;
    r.drive.insert(nullptr);
    CHECK(r.pc.frame(withName(0x0A, "X:A       .BAS")) == std::optional<std::uint8_t>(Ce140fDrive::kNoDisk));
    CHECK(r.pc.frame({0x04, 0xFF}) == std::optional<std::uint8_t>(0x00));
}
