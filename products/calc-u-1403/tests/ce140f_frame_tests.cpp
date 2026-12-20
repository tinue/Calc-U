// The CE-140F's frames on a host folder, through the wire, with the
// computer's side of Port11Computer.hpp: what typing at the prompt does not
// reach cheaply (a file of several blocks, INPUT# into an array, a long
// listing, names the folder hides, a swap while a file is open).

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "Port11/Ce140fDrive.hpp"
#include "Ce140f/HostFolderVolume.hpp"
#include "Port11Computer.hpp"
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
    Ce140fDrive drive{[this](const std::string& l, std::uint8_t) { log.push_back(l); }};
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

// The files of a probe a real PC-1403H with a CE-140F read: how many items
// each gives, and how long they are, is what that drive answered.
TEST(ce140f_frames_input_items) {
    const std::string digits = "0123456789012345678901234567890123456789";
    const std::string line = digits + digits + "01234567890123456789";
    struct Probe {
        std::string bytes;
        std::uint8_t command;   // 13 strings, 14 numbers
        std::vector<std::string> items;
    };
    const std::string numbers = " 1. \r\n-2.5  3. \r\n                  4.  5. \r\n\x1A";
    const std::vector<Probe> probes{
        {numbers, 0x13, {"1. ", "-2.5  3. ", "4.  5. "}},
        {numbers, 0x14, {"1.", "-2.5", "3.", "4.", "5."}},
        {"AB  \r\n  CD\r\n\x1A", 0x13, {"AB  ", "CD"}},
        {"EF                  GH\r\n\x1A", 0x13, {"EF                  GH"}},
        {"\"IJ\"KL,MN\r\n\x1A", 0x13, {"IJ", "KL", "MN"}},
        {"OP\"QR,ST\r\n\x1A", 0x13, {"OP\"QR", "ST"}},
        {"2*3\r\n\x1A", 0x13, {"2*3"}},
        {"UV,,WX\r\n\x1A", 0x13, {"UV", "", "WX"}},
        {"YZ\nAA\rBB\r\n\x1A", 0x13, {"YZ", "AA", "BB"}},
        {"\x1A", 0x13, {""}},
        {line + "\r\n\x1A", 0x13, {line.substr(0, 80), line.substr(80)}},
    };
    Rig r;
    for (const Probe& p : probes) {
        r.folder.write("P.DAT", p.bytes);
        CHECK(r.pc.frame(withName(0x03, "X:P       .DAT", {0x01, 0x02})) == std::optional<std::uint8_t>(0x00));
        for (const std::string& item : p.items) {
            CHECK(r.pc.frame({0x1A, 0x02}) == std::optional<std::uint8_t>(0x00));   // EOF: not yet
            CHECK(r.pc.frame({p.command, 0x02}) == std::optional<std::uint8_t>(0x00));
            const auto got = r.pc.recv(item.size() + 3);   // the item, 00, sum, status
            CHECK_EQ(std::string(got.begin(), got.begin() + static_cast<long>(std::min(got.size(), item.size()))), item);
            CHECK(got.size() == item.size() + 3 && got[item.size()] == 0x00);
        }
        CHECK(r.pc.frame({0x1A, 0x02}) == std::optional<std::uint8_t>(0x01));
        CHECK(r.pc.frame({p.command, 0x02}) == std::optional<std::uint8_t>(Ce140fDrive::kPastEnd));
        CHECK(r.pc.frame({0x04, 0xFF}) == std::optional<std::uint8_t>(0x00));
    }
}

// LOAD of a text: the file's own size, its first byte (17), then its lines
// (12). Only the LF behind a CR is left out; the end reads as 1A.
TEST(ce140f_frames_load_text) {
    struct Probe {
        std::string bytes;
        std::vector<std::string> lines;
    };
    const std::vector<Probe> probes{
        {"1A\r\n2B\r\n\x1A", {"A\r", "2B\r", "\x1A"}},
        {"1A\r\n2B\r\n", {"A\r", "2B\r", "\x1A"}},
        {"1A\r2B\r", {"A\r", "2B\r", "\x1A"}},
        {"1A\n2B\n", {"A\n2B\n\x1A"}},
        {"1A\r\n\n2B\r\n\x1A", {"A\r", "\n2B\r", "\x1A"}},
    };
    Rig r;
    for (const Probe& p : probes) {
        r.folder.write("T.BAS", p.bytes);
        CHECK(r.pc.frame(withName(0x0E, "X:T       .BAS")) == std::optional<std::uint8_t>(0x00));
        const auto size = static_cast<std::uint8_t>(p.bytes.size());
        CHECK(r.pc.recv(5) == (std::vector<std::uint8_t>{0x20, size, 0, 0, static_cast<std::uint8_t>(0x20 + size)}));
        CHECK(r.pc.frame({0x17, 0x01}) == std::optional<std::uint8_t>(0x00));
        CHECK(r.pc.recv(2) == (std::vector<std::uint8_t>{'1', '1'}));
        for (const std::string& line : p.lines) {
            CHECK(r.pc.frame({0x12, 0x01}) == std::optional<std::uint8_t>(0x00));
            const auto got = r.pc.recv(line.size() + 2);   // the line, sum, status
            CHECK(got.size() == line.size() + 2);
            CHECK_EQ(std::string(got.begin(), got.begin() + static_cast<long>(std::min(got.size(), line.size()))), line);
        }
    }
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
    CHECK_EQ(calcu::files::readText(r.folder.path() / "OUT.TXT").value_or(""), std::string("HI\x1A"));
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

// ── The CE-140F's disks (FloppySideVolume over libsharpdx) ───────────────

#include "Ce140f/FloppySideVolume.hpp"
#include "sharpdx/sharpdx.h"
#include "media/Floppy.hpp"
#include "media/SourceTreeMedia.hpp"

namespace {

std::vector<std::uint8_t> bundledDisk(const char* file) {
    calcu::media::FloppyFile f;
    std::string error;
    const auto text = calcu::files::readText(calcu::media::sourceTreeFloppies() + "/" + file);
    CHECK(text && calcu::media::parseFloppyFile(*text, &f, &error));
    return f.image;
}

// The CE-140F with a disk in X: (and one in Y: where given).
struct DiskRig {
    std::array<c1403::FloppyDrive, 2> disks;
    std::vector<std::string> log;
    Ce140fDrive drive{[this](const std::string& l, std::uint8_t) { log.push_back(l); }, "CE-140F"};
    Computer pc{drive.wire(), {}};
    explicit DiskRig(const char* x, const char* y = nullptr) {
        if (x) disks[0].image = bundledDisk(x);
        if (y) disks[1].image = bundledDisk(y);
        drive.insert(Ce140fDrive::kX, std::make_unique<c1403::FloppySideVolume>(disks[0], "X:"));
        drive.insert(Ce140fDrive::kY, std::make_unique<c1403::FloppySideVolume>(disks[1], "Y:"));
    }
    std::optional<std::uint8_t> save(const std::string& name, const std::vector<std::uint8_t>& text) {
        // OPEN for OUTPUT, PRINT# the text, CLOSE: a file of those bytes and 1A.
        if (pc.frame(withName(0x03, name, {0x02, 0x02})) != std::optional<std::uint8_t>(0)) return std::nullopt;
        if (pc.frame({0x15, 0x02}) != std::optional<std::uint8_t>(0)) return std::nullopt;
        std::vector<std::uint8_t> data = text;
        data.push_back(0x00);
        for (std::uint8_t b : data) pc.sendByte(b);
        pc.sendByte(sum(0x00, data, 0, data.size()));
        if (pc.recvByte() != std::optional<std::uint8_t>(0)) return std::nullopt;
        return pc.frame({0x04, 0x02});
    }
};

std::uint32_t freeOf(DiskRig& r, std::uint8_t drive) {
    if (r.pc.frame({0x1D, drive}) != std::optional<std::uint8_t>(0)) return 0;
    const auto b = r.pc.recv(4);
    return b.size() == 4 ? static_cast<std::uint32_t>(b[0] | (b[1] << 8) | (b[2] << 16)) : 0;
}

} // namespace

// A file written on X: is on the disk's side as Sharp's filesystem keeps it:
// 62 464 bytes free on a formatted side, 512 less for a short file; the
// revision tells the media part the disk changed; DSKF of Y: with Y: empty is
// X:'s.
TEST(ce140f_floppy_write_and_free) {
    DiskRig r("formatted.floppy.yaml");
    CHECK_EQ(freeOf(r, 0x01), 62464u);
    const std::uint64_t before = r.disks[0].revision;
    CHECK(r.save("X:DATA    .TXT", {'H', 'I', 0x0D, 0x0A}) == std::optional<std::uint8_t>(0));
    CHECK(r.disks[0].revision > before);
    CHECK_EQ(freeOf(r, 0x01), 62464u - 512u);
    CHECK_EQ(freeOf(r, 0x02), 62464u - 512u);   // Y: empty: X:'s disk
    std::array<SdeDirEntry, SDE_DISK_MAX_ENTRIES> e{};
    std::size_t count = 0;
    CHECK(sde_disk_list(r.disks[0].sideData(), c1403::FloppyDrive::kSideSize, e.data(), e.size(), &count, nullptr) == SDE_OK);
    CHECK(count == 1 && std::string(e[0].name) == "DATA.TXT" && e[0].size == 5);   // CLOSE adds 1A
    // No time stamp: the drive has no clock.
    CHECK(e[0].month == 0 && e[0].day == 0 && e[0].hour == 0);
    // The lamp: X:'s drive worked, Y:'s (empty) not on its own disk.
    CHECK(r.drive.uses(Ce140fDrive::kX) > 0);
    CHECK_EQ(r.drive.uses(Ce140fDrive::kY), std::uint64_t{0});
}

// The disk's own limits: 48 files per side, then "disk full".
TEST(ce140f_floppy_directory_full) {
    DiskRig r("formatted.floppy.yaml");
    for (int i = 0; i < 48; ++i) {
        std::string name = "X:F" + std::to_string(i);
        name.resize(10, ' ');
        CHECK(r.save(name + ".TXT", {'x'}) == std::optional<std::uint8_t>(0));
    }
    CHECK(r.save("X:ONEMORE .TXT", {'x'}) == std::optional<std::uint8_t>(Ce140fDrive::kDiskFull));
}

// An unformatted side answers "not formatted"; INIT formats the side in the
// drive and nothing else.
TEST(ce140f_floppy_init_and_unformatted) {
    DiskRig r("blank.floppy.yaml");
    CHECK(r.pc.frame(withName(0x05, "X:*       .*  ")) == std::optional<std::uint8_t>(Ce140fDrive::kNotFormatted));
    const std::vector<std::uint8_t> side1(r.disks[0].image.begin() + 0x10000, r.disks[0].image.end());
    CHECK(r.pc.frame({0x08, 0x01}) == std::optional<std::uint8_t>(0));
    CHECK(r.pc.frame({0x09}) == std::optional<std::uint8_t>(0));
    CHECK_EQ(freeOf(r, 0x01), 62464u);
    CHECK(std::equal(side1.begin(), side1.end(), r.disks[0].image.begin() + 0x10000));
    // No disk at all.
    DiskRig none(nullptr);
    CHECK(none.pc.frame({0x1D, 0x01}) == std::optional<std::uint8_t>(Ce140fDrive::kNoDisk));
}

// COPY between two drives with a disk each copies at once; SET "P" protects
// the file on the disk; NAME renames it there.
TEST(ce140f_floppy_copy_set_name) {
    DiskRig r("formatted.floppy.yaml", "formatted.floppy.yaml");
    CHECK(r.save("X:A       .TXT", {'1'}) == std::optional<std::uint8_t>(0));
    std::vector<std::uint8_t> copy = withName(0x0D, "X:A       .TXT");
    const auto to = name("Y:B       .TXT");
    copy.insert(copy.end(), to.begin(), to.end());
    CHECK(r.pc.frame(copy) == std::optional<std::uint8_t>(0));   // no disk change asked
    CHECK_EQ(freeOf(r, 0x02), 62464u - 512u);
    CHECK(r.pc.frame(withName(0x0C, "X:A       .TXT", {0x00, 0x01})) == std::optional<std::uint8_t>(0));
    CHECK(r.pc.frame(withName(0x0A, "X:A       .TXT")) == std::optional<std::uint8_t>(Ce140fDrive::kProtected));
    std::vector<std::uint8_t> rename = withName(0x0B, "Y:B       .TXT");
    const auto c = name("Y:C       .TXT");
    rename.insert(rename.end(), c.begin(), c.end());
    CHECK(r.pc.frame(rename) == std::optional<std::uint8_t>(0));
    CHECK(r.pc.frame(withName(0x05, "Y:C       .TXT")) == std::optional<std::uint8_t>(0));
    CHECK(r.pc.recv(2)[0] == 1);
}

// A disk taken out writes the drive's open file onto it first.
TEST(ce140f_floppy_change_writes_open_file) {
    DiskRig r("formatted.floppy.yaml");
    CHECK(r.pc.frame(withName(0x03, "X:OUT     .TXT", {0x02, 0x02})) == std::optional<std::uint8_t>(0));
    r.drive.mediumChanging(Ce140fDrive::kX);
    std::array<SdeDirEntry, SDE_DISK_MAX_ENTRIES> e{};
    std::size_t count = 0;
    CHECK(sde_disk_list(r.disks[0].sideData(), c1403::FloppyDrive::kSideSize, e.data(), e.size(), &count, nullptr) == SDE_OK);
    CHECK(count == 1 && std::string(e[0].name) == "OUT.TXT");
    CHECK(r.pc.frame({0x15, 0x02}) == std::optional<std::uint8_t>(Ce140fDrive::kNotOpen));
}

// COPY with wildcards between two drives: every matching file, a '*' of the
// target keeping the source's name; none matching is an error.
TEST(ce140f_floppy_copy_wildcards) {
    DiskRig r("formatted.floppy.yaml", "formatted.floppy.yaml");
    for (const char* n : {"X:A1      .TXT", "X:A2      .TXT", "X:B1      .DAT"})
        CHECK(r.save(n, {'x'}) == std::optional<std::uint8_t>(0));
    const auto copy = [&](const char* from, const char* to) {
        std::vector<std::uint8_t> f = withName(0x0D, from);
        const auto t = name(to);
        f.insert(f.end(), t.begin(), t.end());
        return r.pc.frame(f);
    };
    const auto count = [&](const char* pattern) {
        CHECK(r.pc.frame(withName(0x05, pattern)) == std::optional<std::uint8_t>(0));
        return static_cast<int>(r.pc.recv(2).at(0));
    };
    CHECK(copy("X:*       .TXT", "Y:*       .BAK") == std::optional<std::uint8_t>(0));
    CHECK_EQ(count("Y:*       .*  "), 2);
    CHECK_EQ(count("Y:A?      .BAK"), 2);
    CHECK(copy("X:*       .*  ", "Y:*       .*  ") == std::optional<std::uint8_t>(0));
    CHECK_EQ(count("Y:*       .*  "), 5);
    CHECK(copy("X:Z*      .*  ", "Y:*       .*  ") == std::optional<std::uint8_t>(Ce140fDrive::kNotFound));
}

// KILL, NAME (the old and the new name) and SET refuse a file that is open,
// SET of a pattern before it changes any; closed, they work. APPEND wants a
// file that is there.
TEST(ce140f_frames_open_file_is_kept) {
    Rig r;
    r.folder.write("A.TXT", "a");
    r.folder.write("B.TXT", "b");
    const std::optional<std::uint8_t> ok(0x00), open(Ce140fDrive::kFileOpen);
    const auto rename = [&](const char* from, const char* to) {
        std::vector<std::uint8_t> f = withName(0x0B, from);
        const auto t = name(to);
        f.insert(f.end(), t.begin(), t.end());
        return r.pc.frame(f);
    };
    CHECK(r.pc.frame(withName(0x03, "X:NEW     .TXT", {0x03, 0x02})) == std::optional<std::uint8_t>(Ce140fDrive::kNotFound));
    CHECK(r.pc.frame(withName(0x03, "X:B       .TXT", {0x01, 0x02})) == ok);
    CHECK(r.pc.frame(withName(0x03, "X:C       .TXT", {0x02, 0x03})) == ok);
    CHECK(r.pc.frame(withName(0x0A, "X:B       .TXT")) == open);
    CHECK(rename("X:B       .TXT", "X:D       .TXT") == open);
    CHECK(rename("X:A       .TXT", "X:C       .TXT") == open);   // open for OUTPUT, not on the disk yet
    CHECK(r.pc.frame(withName(0x0C, "X:*       .TXT", {0x00, 0x01})) == open);
    CHECK(r.pc.frame({0x04, 0xFF}) == ok);
    CHECK(r.pc.frame(withName(0x0A, "X:A       .TXT")) == ok);   // SET left it unprotected
    CHECK(rename("X:B       .TXT", "X:D       .TXT") == ok);
    CHECK(r.pc.frame(withName(0x0A, "X:D       .TXT")) == ok);
}
