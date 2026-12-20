// The CE-140F's frames on a host folder, through the wire, with the
// computer's side of Port11Computer.hpp: what typing at the prompt does not
// reach cheaply (a file of several blocks, INPUT# into an array, a long
// listing, names the folder hides, a swap while a file is open).

#include <algorithm>
#include <cstdint>
#include <map>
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
using c1403::Ce140fWire;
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
    Ce140fDrive drive{[this](const std::vector<std::uint8_t>& b) { wire.send(b); },
                      [this](const std::string& l, std::uint8_t) { log.push_back(l); }};
    Ce140fWire wire{drive};
    Computer pc{wire, {}};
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
    Ce140fDrive drive{[this](const std::vector<std::uint8_t>& b) { wire.send(b); },
                      [this](const std::string& l, std::uint8_t) { log.push_back(l); }, "CE-140F"};
    Ce140fWire wire{drive};
    Computer pc{wire, {}};
    explicit DiskRig(const char* x, const char* y = nullptr) {
        if (x) disks[0].image = bundledDisk(x);
        if (y) disks[1].image = bundledDisk(y);
        drive.insert(Ce140fDrive::kX, std::make_unique<c1403::FloppySideVolume>(disks[0], "X:"));
        drive.insert(Ce140fDrive::kY, std::make_unique<c1403::FloppySideVolume>(disks[1], "Y:"));
        if (y) drive.setDrives(2);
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

// ── Pieces ──────────────────────────────────────────────────────────────

namespace {

// A volume that shows how the drive uses it: the largest piece, the files
// open at once, and one that fails on request.
struct PieceVolume final : c1403::Ce140fVolume {
    using Bytes = std::vector<std::uint8_t>;
    using Error = c1403::VolumeError;
    struct State {
        std::map<std::string, Bytes> files;
        std::size_t largest = 0;
        int open = 0, commits = 0;
        std::uint32_t readsFailFrom = UINT32_MAX, fullAt = UINT32_MAX;
    };
    struct Reader final : c1403::VolumeReader {
        State& s;
        Bytes bytes;
        Reader(State& state, Bytes b) : s(state), bytes(std::move(b)) { ++s.open; }
        ~Reader() override { --s.open; }
        std::uint32_t size() const override { return static_cast<std::uint32_t>(bytes.size()); }
        bool isProtected() const override { return false; }
        Error read(std::uint32_t at, std::uint8_t* to, std::size_t n) override {
            CHECK(n > 0 && at + n <= bytes.size());
            s.largest = std::max(s.largest, n);
            if (at + n > s.readsFailFrom) return Error::Io;
            std::copy_n(bytes.begin() + static_cast<long>(at), n, to);
            return Error::None;
        }
    };
    struct Writer final : c1403::VolumeWriter {
        State& s;
        std::string name;
        Bytes bytes;
        Writer(State& state, std::string n, Bytes b) : s(state), name(std::move(n)), bytes(std::move(b)) { ++s.open; }
        ~Writer() override { --s.open; }
        std::uint32_t size() const override { return static_cast<std::uint32_t>(bytes.size()); }
        Error write(const std::uint8_t* b, std::size_t n) override {
            s.largest = std::max(s.largest, n);
            if (bytes.size() + n > s.fullAt) return Error::DiskFull;
            bytes.insert(bytes.end(), b, b + n);
            return Error::None;
        }
        Error commit() override {
            ++s.commits;
            s.files[name] = bytes;
            return Error::None;
        }
    };
    State& s;
    explicit PieceVolume(State& state) : s(state) {}
    std::vector<c1403::VolumeEntry> list(const std::string&, Error& why) override {
        why = Error::Io;
        return {};
    }
    std::unique_ptr<c1403::VolumeReader> open(const std::string& n, Error& why) override {
        const auto f = s.files.find(n);
        if (f != s.files.end()) return std::make_unique<Reader>(s, f->second);
        why = Error::NotFound;
        return nullptr;
    }
    std::unique_ptr<c1403::VolumeWriter> create(const std::string& n, c1403::NewFile, std::uint32_t keep, Error&) override {
        Bytes old = keep ? s.files.at(n) : Bytes{};
        CHECK(keep <= old.size());
        old.resize(keep);
        return std::make_unique<Writer>(s, n, std::move(old));
    }
    Error remove(const std::string&) override { return Error::Refused; }
    Error rename(const std::string&, const std::string&) override { return Error::Refused; }
    Error setProtected(const std::string&, bool) override { return Error::Refused; }
    std::uint64_t freeBytes() override { return 0; }
    Error format() override { return Error::Refused; }
    std::string where() const override { return "pieces"; }
};

struct PieceRig : Rig {
    PieceVolume::State x, y;
    std::optional<std::uint8_t> ok{0x00};
    PieceRig() { drive.insert(std::make_unique<PieceVolume>(x)); }
    ~PieceRig() {   // the drive's files go before what they count in
        drive.selected(Ce140fWire::kSelectAlone);
        drive.insert(Ce140fDrive::kX, nullptr);
        drive.insert(Ce140fDrive::kY, nullptr);
    }
    static PieceVolume::Bytes text(std::size_t n) {   // lines of 40 bytes
        PieceVolume::Bytes b(n, 'x');
        for (std::size_t i = 39; i < n; i += 40) b[i - 1] = 0x0D, b[i] = 0x0A;
        return b;
    }
    std::optional<std::uint8_t> copy(const char* from, const char* to) {
        std::vector<std::uint8_t> f = withName(0x0D, from);
        const auto t = name(to);
        f.insert(f.end(), t.begin(), t.end());
        return pc.frame(f);
    }
    // A block of SAVE or the text of PRINT# and SAVE ,A, its sum, the status.
    std::optional<std::uint8_t> data(const PieceVolume::Bytes& b) {
        for (std::uint8_t c : b) CHECK(pc.sendByte(c));
        CHECK(pc.sendByte(sum(0x00, b, 0, b.size())));
        return pc.recvByte();
    }
};

} // namespace

// Every way through the drive moves a long file in pieces of at most 256
// bytes, and closes what it opened.
TEST(ce140f_pieces_are_small) {
    PieceRig r;
    const auto file = PieceRig::text(3000);
    r.x.files["A       TXT"] = file;
    // LOAD, its lines: pieces and line ends do not meet.
    CHECK(r.pc.frame(withName(0x0E, "X:A       .TXT")) == r.ok);
    CHECK(r.pc.recv(5).size() == 5);
    for (int line = 0; line < 75; ++line) {
        CHECK(r.pc.frame({0x12, 0x01}) == r.ok);
        const auto got = r.pc.recv(41);   // 38 and CR, sum, status
        CHECK(got.size() == 41 && got[37] == 'x' && got[38] == 0x0D && got[40] == 0x00);
    }
    CHECK(r.pc.frame({0x12, 0x01}) == r.ok);
    CHECK(r.pc.recv(3) == (std::vector<std::uint8_t>{0x1A, 0x1A, 0x00}));
    // INPUT#, its items, LOC behind them.
    CHECK(r.pc.frame(withName(0x03, "X:A       .TXT", {0x01, 0x02})) == r.ok);
    for (int line = 0; line < 75; ++line) {
        CHECK(r.pc.frame({0x1A, 0x02}) == r.ok);
        CHECK(r.pc.frame({0x13, 0x02}) == r.ok);
        CHECK_EQ(r.pc.recv(41).size(), std::size_t{41});   // 38, 00, sum, status
    }
    CHECK(r.pc.frame({0x1A, 0x02}) == std::optional<std::uint8_t>(0x01));
    CHECK(r.pc.frame({0x1C, 0x02}) == r.ok);
    CHECK(r.pc.recv(3) == (std::vector<std::uint8_t>{12, 0, 12}));
    CHECK_EQ(r.x.open, 1);
    CHECK(r.pc.frame({0x04, 0xFF}) == r.ok);
    // COPY, and APPEND behind what is kept.
    CHECK(r.copy("X:A       .TXT", "X:B       .TXT") == r.ok);
    CHECK(r.x.files["B       TXT"] == file);
    r.x.files["B       TXT"].push_back(0x1A);
    r.x.files["B       TXT"].push_back('?');   // behind the 1A: gone
    CHECK(r.pc.frame(withName(0x03, "X:B       .TXT", {0x03, 0x02})) == r.ok);
    CHECK(r.pc.frame({0x15, 0x02}) == r.ok);
    CHECK(r.data({'E', 0x00}) == r.ok);
    CHECK(r.pc.frame({0x1B, 0x02}) == r.ok);
    CHECK(r.pc.recv(4)[0] == (3001 & 0xFF));
    CHECK(r.pc.frame({0x04, 0x02}) == r.ok);
    auto appended = file;
    appended.push_back('E');
    appended.push_back(0x1A);
    CHECK(r.x.files["B       TXT"] == appended);
    CHECK_EQ(r.x.largest, std::size_t{256});
    CHECK_EQ(r.x.open, 0);
}

// SAVE in two blocks. BRK after the first: the old file stays, and the next
// command gives up the new one.
TEST(ce140f_loc) {
    // Measured on a real CE-140F (LOCMEAS.BAS, 2026-12-20): LOC before CLOSE, and at the end of INPUT#.
    struct Size { std::size_t bytes; std::uint8_t written, read; };
    for (const Size& size : {Size{3, 0, 1}, {80, 0, 1}, {254, 0, 1}, {256, 1, 2}, {258, 1, 2}, {512, 2, 3}, {1000, 3, 4}}) {
        PieceRig r;
        const auto loc = [&r] {
            CHECK(r.pc.frame({0x1C, 0x02}) == r.ok);
            return static_cast<int>(r.pc.recv(3)[0]);
        };
        CHECK(r.pc.frame(withName(0x03, "X:LOCM    .DAT", {0x02, 0x02})) == r.ok);
        CHECK_EQ(loc(), 0);
        // Lines of 80 bytes and a shorter one, each with its CR LF.
        std::size_t items = 0;
        for (std::size_t left = size.bytes; left; ++items) {
            const std::size_t n = std::min<std::size_t>(left, 80);
            std::vector<std::uint8_t> line(n - 2, '1');
            line.insert(line.end(), {0x0D, 0x0A, 0x00});
            CHECK(r.pc.frame({0x15, 0x02}) == r.ok);
            CHECK(r.data(line) == r.ok);
            left -= n;
        }
        CHECK_EQ(loc(), static_cast<int>(size.written));
        CHECK(r.pc.frame({0x04, 0x02}) == r.ok);
        CHECK(r.pc.frame(withName(0x03, "X:LOCM    .DAT", {0x01, 0x02})) == r.ok);
        CHECK_EQ(loc(), 1);
        for (std::size_t i = 0; i < items; ++i) {
            CHECK(r.pc.frame({0x13, 0x02}) == r.ok);
            const std::size_t left = size.bytes - i * 80;
            r.pc.recv(static_cast<int>(std::min<std::size_t>(left, 80) - 2 + 3));   // the item, 00, sum, status
            if (i == 0) CHECK_EQ(loc(), 1);
        }
        CHECK(r.pc.frame({0x1A, 0x02}) == std::optional<std::uint8_t>(0x01));
        CHECK_EQ(loc(), static_cast<int>(size.read));
    }
}

TEST(ce140f_pieces_save_and_brk) {
    PieceRig r;
    const auto file = PieceRig::text(400);
    const PieceVolume::Bytes first(file.begin(), file.begin() + 256), second(file.begin() + 256, file.end());
    for (const bool brk : {true, false}) {
        r.x.files["S       BAS"] = {'o', 'l', 'd'};
        CHECK(r.pc.frame(withName(0x10, "X:S       .BAS", {0x20})) == r.ok);
        CHECK(r.pc.frame({0x11, 0x00, 400 & 0xFF, 400 >> 8, 0x00}) == r.ok);
        CHECK(r.data(first) == r.ok);
        if (!brk) CHECK(r.data(second) == r.ok);
        CHECK(r.pc.frame({0x04, 0xFF}) == r.ok);
        CHECK(r.x.files["S       BAS"] == (brk ? PieceVolume::Bytes{'o', 'l', 'd'} : file));
        CHECK_EQ(r.x.commits, brk ? 0 : 1);
        CHECK_EQ(r.x.open, 0);
    }
    // Without a file begun: an error, nothing is written.
    CHECK(r.pc.frame({0x11, 0x00, 0x05, 0x00, 0x00}) == std::optional<std::uint8_t>(Ce140fDrive::kNotOpen));
    CHECK(r.pc.frame({0x16, 0x01}) == std::optional<std::uint8_t>(Ce140fDrive::kNotOpen));
}

// A volume that fails between two pieces: each command ends with an error,
// the LOAD whose status is out with a wrong sum; INPUT# can try again.
TEST(ce140f_pieces_errors) {
    PieceRig r;
    const std::optional<std::uint8_t> io(Ce140fDrive::kIoError), full(Ce140fDrive::kDiskFull);
    r.x.files["A       TXT"] = PieceRig::text(600);
    r.x.readsFailFrom = 256;
    CHECK(r.pc.frame(withName(0x0E, "X:A       .TXT")) == r.ok);
    CHECK(r.pc.recv(5).size() == 5);
    CHECK(r.pc.frame({0x0F, 0x00}) == r.ok);
    const auto good = r.pc.recv(257), bad = r.pc.recv(257);
    CHECK(good.size() == 257 && good[256] == sum(0, good, 0, 256));
    CHECK(bad.size() == 257 && bad[256] != sum(0, bad, 0, 256));
    r.pc.pass(50 * c1403::test::kMs);
    CHECK(!r.wire.ack() && !r.wire.sending());   // nothing after it
    CHECK_EQ(r.log.size(), std::size_t{1});

    CHECK(r.pc.frame(withName(0x03, "X:A       .TXT", {0x01, 0x02})) == r.ok);
    for (int i = 0; i < 6; ++i) {
        CHECK(r.pc.frame({0x13, 0x02}) == r.ok);
        CHECK_EQ(r.pc.recv(41).size(), std::size_t{41});
    }
    CHECK(r.pc.frame({0x13, 0x02}) == io);   // over the end of the first piece
    r.x.readsFailFrom = UINT32_MAX;
    CHECK(r.pc.frame({0x13, 0x02}) == r.ok);
    CHECK_EQ(r.pc.recv(41).size(), std::size_t{41});
    CHECK(r.pc.frame({0x04, 0xFF}) == r.ok);

    // A listing that fails is not an empty disk.
    CHECK(r.pc.frame(withName(0x05, "X:*       .*  ")) == io);
    CHECK(r.pc.frame(withName(0x0C, "X:*       .*  ", {0x00, 0x01})) == io);
    CHECK(r.copy("X:*       .*  ", "X:*       .BAK") == io);
    // A file without line ends is not taken for one line.
    r.x.files["L       TXT"] = PieceVolume::Bytes(5000, 0x0A);
    CHECK(r.pc.frame(withName(0x0E, "X:L       .TXT")) == r.ok);
    CHECK(r.pc.recv(5).size() == 5);
    CHECK(r.pc.frame({0x12, 0x01}) == io);
    r.x.files.erase("L       TXT");

    r.x.fullAt = 300;
    CHECK(r.copy("X:A       .TXT", "X:B       .TXT") == full);
    CHECK(r.pc.frame(withName(0x03, "X:C       .TXT", {0x02, 0x02})) == r.ok);
    r.x.fullAt = 1;
    CHECK(r.pc.frame({0x15, 0x02}) == r.ok);
    CHECK(r.data({'1', '2', 0x00}) == full);
    CHECK(r.x.files.size() == 1);
}

// ── One drive, two drives ───────────────────────────────────────────────

// One: Y: is the disk in X:, whatever Y: holds, and a COPY between the
// letters asks for the other disk; its sources stay readable.
TEST(ce140f_one_drive) {
    PieceRig r;
    r.drive.insert(Ce140fDrive::kY, std::make_unique<PieceVolume>(r.y));
    r.x.files["A       TXT"] = PieceRig::text(600);
    CHECK(r.pc.frame(withName(0x03, "Y:A       .TXT", {0x01, 0x02})) == r.ok);
    CHECK(r.copy("X:A       .TXT", "Y:B       .TXT") == std::optional<std::uint8_t>(Ce140fDrive::kChangeDisk));
    PieceVolume::State other;
    r.drive.insert(std::make_unique<PieceVolume>(other));
    CHECK(r.pc.sendByte(0xFF));
    CHECK(r.pc.recvByte() == r.ok);
    CHECK(other.files["B       TXT"] == r.x.files["A       TXT"]);
    CHECK(r.y.files.empty() && r.x.files.size() == 1);
    CHECK_EQ(r.x.open, 0);
    // BRK at the prompt: the sources are closed.
    CHECK(r.copy("X:B       .TXT", "Y:C       .TXT") == std::optional<std::uint8_t>(Ce140fDrive::kChangeDisk));
    CHECK_EQ(other.open, 1);
    CHECK(r.pc.frame({0x04, 0xFF}) == r.ok);
    CHECK_EQ(other.open, 0);
    r.drive.insert(nullptr);
}

// Two: each letter has its own disk; without one it is "no disk".
TEST(ce140f_two_drives) {
    PieceRig r;
    r.drive.setDrives(2);
    const std::optional<std::uint8_t> noDisk(Ce140fDrive::kNoDisk);
    r.x.files["A       TXT"] = PieceRig::text(600);
    CHECK(r.pc.frame({0x1D, 0x02}) == noDisk);
    CHECK(r.copy("X:A       .TXT", "Y:B       .TXT") == noDisk);
    r.drive.insert(Ce140fDrive::kY, std::make_unique<PieceVolume>(r.y));
    CHECK(r.copy("X:A       .TXT", "Y:B       .TXT") == r.ok);
    CHECK(r.y.files["B       TXT"] == r.x.files["A       TXT"]);
    CHECK(r.pc.frame(withName(0x03, "Y:A       .TXT", {0x01, 0x02})) == std::optional<std::uint8_t>(Ce140fDrive::kNotFound));
}
