// The host drive with the PC-1403H's own ROM: its disk commands (bank 0A)
// talk to the emulated CE-140F on the 11-pin port, the files land in a
// folder. Programs and direct commands are typed at the prompt as a user
// would (NEW in PRO mode: in RUN mode it is an error). Skipped without
// roms/.

#include <array>
#include <filesystem>
#include <fstream>
#include <string>

#include "HarnessRun1403.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "files/Files.hpp"
#include "media/Floppy.hpp"
#include "sharpdx/sharpdx.h"
#include "testing/TempFolder.hpp"

namespace {

namespace fs = std::filesystem;
using c1403::test::command;
using c1403::test::has;
using c1403::test::mode;
using c1403::test::Run;
using calcu::testing::TempFolder;

// Cold booted, MEMORY ALL CLEAR answered, the host drive on `folder`, in
// RUN mode.
bool ready(Run& r, const TempFolder& folder) {
    if (!c1403::test::ready(r, c1403::kPc1403H)) return false;
    CHECK_EQ(r.line("host-drive " + folder.str()), std::string("done\n"));
    return mode(r, "RUN");
}

// The program `lines` typed in PRO mode after NEW, then back in RUN mode.
void program(Run& r, std::initializer_list<const char*> lines) {
    mode(r, "PRO");
    command(r, "NEW");
    for (const char* l : lines) command(r, l);
    mode(r, "RUN");
}

std::string fileText(const TempFolder& f, const char* name) {
    return calcu::files::readText(f.path() / name).value_or("<missing>");
}

bool ok(const std::string& display) { return !has(display, "ERROR"); }

} // namespace

// SAVE writes the 16-byte header and the program as the ROM sends them;
// LOAD reads them back; LOAD of a name with no extension finds .BAS.
TEST(ce140f_rom_save_and_load_binary) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive");
    Run r;
    if (!ready(r, folder)) return;
    program(r, {"10 PRINT 7*6"});
    CHECK(ok(command(r, "SAVE \"X:T\"")));
    const std::string bytes = fileText(folder, "T.BAS");
    CHECK(bytes.size() > 17 && static_cast<unsigned char>(bytes[0]) == 0xFF && bytes[1] == 0x20 && bytes[4] == 0x21 &&
          bytes[15] == 0x0F && static_cast<unsigned char>(bytes.back()) == 0xFF);
    program(r, {});
    CHECK(ok(command(r, "LOAD \"X:T\"")));
    command(r, "RUN");
    CHECK_EQ(r.line("expect 42"), std::string("done\n"));
}

// SAVE ,A writes text with CR LF and a closing 1A; LOAD tokenizes it, without
// the 1A too.
TEST(ce140f_rom_save_and_load_ascii) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-ascii");
    Run r;
    if (!ready(r, folder)) return;
    program(r, {"10 A=6", "20 PRINT A*7"});
    CHECK(ok(command(r, "SAVE \"X:A\",A")));
    const std::string text = fileText(folder, "A.BAS");
    CHECK(has(text, "10 A=6\r\n") && has(text, "\r\n\x1A") && text.back() == '\x1A');
    program(r, {});
    CHECK(ok(command(r, "LOAD \"X:A\"")));
    command(r, "RUN");
    CHECK_EQ(r.line("expect 42"), std::string("done\n"));
    folder.write("HOST.BAS", "10 B=5\r\n20 PRINT B*9\r\n");
    program(r, {});
    CHECK(ok(command(r, "LOAD \"X:host\"")));   // lower case finds HOST.BAS
    command(r, "RUN");
    CHECK_EQ(r.line("expect 45"), std::string("done\n"));
}

// A text with bare LFs goes to the ROM as it is: it drops them, sees no line
// end and loads nothing, so the program in memory stays.
TEST(ce140f_rom_bare_lf_does_not_load) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-lf");
    Run r;
    if (!ready(r, folder)) return;
    folder.write("LF.BAS", "10 B=5\n20 PRINT B*9\n");
    program(r, {"10 PRINT 7*6"});
    CHECK(ok(command(r, "LOAD \"X:LF\"")));
    command(r, "RUN");
    CHECK_EQ(r.line("expect 42"), std::string("done\n"));
}

// OPEN, PRINT#, CLOSE, then INPUT#, EOF and LOF on the file read back.
TEST(ce140f_rom_data_file) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-data");
    Run r;
    if (!ready(r, folder)) return;
    program(r, {"10 OPEN \"X:D.TXT\" FOR OUTPUT AS #2", "20 PRINT #2,\"AB\"", "30 PRINT #2,12",
                "40 CLOSE #2", "50 OPEN \"X:D.TXT\" FOR INPUT AS #3", "60 INPUT #3,A$,B",
                "70 PRINT A$;B+1;EOF(3);LOF 3", "80 CLOSE"});
    const std::string shown = command(r, "RUN");
    CHECK(ok(shown));
    CHECK(has(fileText(folder, "D.TXT"), "AB\r\n"));
    const std::string size = std::to_string(fileText(folder, "D.TXT").size());
    CHECK(has(shown, "AB") && has(shown, "13") && has(shown, size));
    // A third item is past the end: ERROR 8.
    program(r, {"10 OPEN \"X:D.TXT\" FOR INPUT AS #2", "20 INPUT #2,A$,B,C", "30 CLOSE"});
    CHECK(has(command(r, "RUN"), "ERROR 8"));
    command(r, "CLOSE");
}

// The bytes a real CE-140F wrote for these lines: CLOSE ends each file with
// 1A, an empty one too; APPEND writes in place of that 1A.
TEST(ce140f_rom_close_ends_with_1a) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-eof");
    Run r;
    if (!ready(r, folder)) return;
    program(r, {"10 DIM A(2):A(1)=1:A(2)=2", "20 OPEN \"X:E0.DAT\" FOR OUTPUT AS #2:CLOSE #2",
                "30 OPEN \"X:E1.DAT\" FOR OUTPUT AS #2:PRINT #2,\"AB\":CLOSE #2",
                "40 OPEN \"X:E1.DAT\" FOR APPEND AS #2:PRINT #2,\"CD\":CLOSE #2",
                "50 OPEN \"X:E2.DAT\" FOR OUTPUT AS #2:PRINT #2,A(*):CLOSE #2"});
    CHECK(ok(command(r, "RUN")));
    CHECK_EQ(fileText(folder, "E0.DAT"), std::string("\x1A"));
    CHECK_EQ(fileText(folder, "E1.DAT"), std::string("AB\r\nCD\r\n\x1A"));
    CHECK_EQ(fileText(folder, "E2.DAT"), std::string(" 0. \r\n 1. \r\n 2. \r\n\x1A"));
}

// What PRINT# wrote INPUT# reads back item by item: a number's space before
// its line end is no item of its own, in an array and between strings.
TEST(ce140f_rom_print_input_round_trip) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-round-trip");
    Run r;
    if (!ready(r, folder)) return;
    program(r, {"10 DIM A(3),B(3):A(1)=1:A(2)=2:A(3)=3",
                "20 OPEN \"X:A.DAT\" FOR OUTPUT AS #2:PRINT #2,A(*):CLOSE",
                "30 OPEN \"X:A.DAT\" FOR INPUT AS #2:INPUT #2,B(*):CLOSE",
                "40 OPEN \"X:R.DAT\" FOR OUTPUT AS #2:PRINT #2,\"R \";7",
                "45 PRINT #2,49:PRINT #2,\"S\":CLOSE",
                "50 OPEN \"X:R.DAT\" FOR INPUT AS #2:INPUT #2,A$,N,B$:CLOSE",
                "60 PRINT B(1)*100+B(2)*10+B(3);A$;N;B$"});
    const std::string shown = command(r, "RUN");
    CHECK(ok(shown));
    CHECK(has(shown, "123.R  7. 49.S"));   // a string keeps the space that ends its line
}

// FILES counts and shows the files; KILL, NAME and SET (P: the owner's
// write permission) change the folder; a protected file stays.
TEST(ce140f_rom_files_kill_name_set) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-files");
    folder.write("ONE.TXT", "1\r\n");
    folder.write("TWO.TXT", "2\r\n");
    folder.write("a long name.txt", "x");   // not 8.3: not shown, never touched
    Run r;
    if (!ready(r, folder)) return;
    CHECK(has(command(r, "FILES"), "ONE     .TXT"));
    r.line("key enter");
    r.line("wait");
    CHECK(has(r.line("display-text"), "TWO     .TXT"));
    r.line("key enter");
    r.line("wait");
    CHECK(ok(command(r, "NAME \"X:ONE.TXT\" AS \"X:UNO.TXT\"")));
    CHECK(fs::exists(folder.path() / "UNO.TXT") && !fs::exists(folder.path() / "ONE.TXT"));
    CHECK(ok(command(r, "SET \"X:TWO.TXT\",\"P\"")));
    CHECK(has(command(r, "KILL \"X:TWO.TXT\""), "ERROR"));
    CHECK(fs::exists(folder.path() / "TWO.TXT"));
    CHECK(ok(command(r, "SET \"X:TWO.TXT\",\" \"")));
    CHECK(ok(command(r, "KILL \"X:TWO.TXT\"")));
    CHECK(!fs::exists(folder.path() / "TWO.TXT"));
    CHECK(fs::exists(folder.path() / "a long name.txt"));
    // DSKF: the folder's free bytes (some).
    CHECK(ok(command(r, "DSKF(1)")));
}

// INIT never touches the folder: refused, every file as it was.
TEST(ce140f_rom_init_is_refused) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-init");
    folder.write("KEEP.BAS", "10 PRINT 1\r\n\x1A");
    folder.write("other file.dat", "data");
    Run r;
    if (!ready(r, folder)) return;
    CHECK(has(command(r, "INIT \"X:\""), "ERROR 8"));
    CHECK_EQ(fileText(folder, "KEEP.BAS"), std::string("10 PRINT 1\r\n\x1A"));
    CHECK_EQ(fileText(folder, "other file.dat"), std::string("data"));
    int count = 0;
    for ([[maybe_unused]] const auto& e : fs::directory_iterator(folder.path())) ++count;
    CHECK_EQ(count, 2);
}

// COPY within the drive, and from X: to Y:: the PC asks for the other disk,
// Host Drive… swaps the folder (no power cycle), ENTER writes the copy there.
TEST(ce140f_rom_copy_with_disk_swap) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder one("c1403-host-drive-one"), two("c1403-host-drive-two");
    one.write("SRC.TXT", "copy me\r\n");
    Run r;
    if (!ready(r, one)) return;
    CHECK(ok(command(r, "COPY \"X:SRC.TXT\" TO \"X:DUP.TXT\"")));
    CHECK_EQ(fileText(one, "DUP.TXT"), std::string("copy me\r\n"));
    CHECK(has(command(r, "COPY \"X:SRC.TXT\" TO \"Y:OUT.TXT\""), "INSERT DISK"));
    CHECK_EQ(r.line("host-drive " + two.str()), std::string("done\n"));
    r.line("key enter");
    r.line("wait");
    CHECK(ok(r.line("display-text")));
    CHECK_EQ(fileText(two, "OUT.TXT"), std::string("copy me\r\n"));
    CHECK(!fs::exists(one.path() / "OUT.TXT"));
}

// COPY "X:*.*" TO "Y:*.*" asks for the other disk once, then writes every
// file there.
TEST(ce140f_rom_copy_all_with_disk_swap) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder one("c1403-host-drive-all-one"), two("c1403-host-drive-all-two");
    one.write("A.TXT", "a\r\n");
    one.write("B.DAT", "b\r\n");
    Run r;
    if (!ready(r, one)) return;
    CHECK(has(command(r, "COPY \"X:*.*\" TO \"Y:*.*\""), "INSERT DISK"));
    CHECK_EQ(r.line("host-drive " + two.str()), std::string("done\n"));
    r.line("key enter");
    r.line("wait");
    const std::string shown = r.line("display-text");
    CHECK(ok(shown) && !has(shown, "INSERT DISK"));
    CHECK_EQ(fileText(two, "A.TXT"), std::string("a\r\n"));
    CHECK_EQ(fileText(two, "B.DAT"), std::string("b\r\n"));
}

// APPEND to a missing file, and KILL, NAME and SET of an open one: ERROR 8,
// the folder as it was.
TEST(ce140f_rom_open_and_missing_files) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-open");
    folder.write("A.TXT", "a\r\n");
    Run r;
    if (!ready(r, folder)) return;
    CHECK(has(command(r, "OPEN \"X:NEW.TXT\" FOR APPEND AS #3"), "ERROR 8"));
    r.line("key cce");
    CHECK(ok(command(r, "OPEN \"X:A.TXT\" FOR INPUT AS #2")));
    for (const char* refused : {"KILL \"X:A.TXT\"", "NAME \"X:A.TXT\" AS \"X:B.TXT\"", "SET \"X:A.TXT\",\"P\""}) {
        CHECK(has(command(r, refused), "ERROR 8"));
        r.line("key cce");
    }
    CHECK(ok(command(r, "CLOSE")));
    CHECK(!fs::exists(folder.path() / "NEW.TXT"));
    CHECK(ok(command(r, "KILL \"X:A.TXT\"")));
    CHECK(!fs::exists(folder.path() / "A.TXT"));
}

// A cold start and a power-off with the drive plugged in: select 45 is
// answered, nothing hangs; an open file is written at power-off.
TEST(ce140f_rom_cold_start_with_drive) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-host-drive-boot");
    Run r;
    if (!ready(r, folder)) return;
    program(r, {"10 OPEN \"X:LOG.TXT\" FOR OUTPUT AS #2", "20 PRINT #2,\"ON\""});
    CHECK(ok(command(r, "RUN")));
    CHECK_EQ(r.line("switch power off"), std::string("done\n"));
    r.line("wait 1s");
    CHECK(has(fileText(folder, "LOG.TXT"), "ON\r\n"));
    CHECK_EQ(r.line("switch power on"), std::string("done\n"));
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    r.line("wait");
    CHECK(has(r.line("display-text"), "MEMORY ALL CLEAR O.K.?"));
    r.line("key enter");
    r.line("wait");
    CHECK(has(r.line("display-text"), "0."));
}

// ── The CE-140F with its disks ──────────────────────────────────────────

namespace {

// Cold booted, the CE-140F plugged in (no power cycle), Formatted in X: (and
// in Y: with `both`), in RUN mode.
bool readyFloppy(Run& r, bool both = false) {
    if (!c1403::test::ready(r, c1403::kPc1403H)) return false;
    CHECK_EQ(r.line("attach disk-drive CE-140F"), std::string("done\n"));
    CHECK_EQ(r.line("floppy { name: Formatted }"), std::string("done\n"));
    if (both) CHECK_EQ(r.line("floppy { name: Formatted, place: floppy-y }"), std::string("done\n"));
    return mode(r, "RUN");
}

} // namespace

// SAVE and LOAD on X:, FILES, DSKF less one cluster; the disk saved as a file
// is the Sharp pocket floppy (version 3) whose side libsharpdx lists.
TEST(ce140f_rom_floppy_save_load_and_file) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-ce140f-disk");
    Run r;
    if (!readyFloppy(r)) return;
    program(r, {"10 PRINT 7*6"});
    CHECK(ok(command(r, "SAVE \"X:T\"")));
    CHECK(has(command(r, "DSKF(1)"), "61952"));
    CHECK(has(command(r, "FILES"), "T       .BAS"));
    r.line("key enter");
    r.line("wait");
    program(r, {});
    CHECK(ok(command(r, "LOAD \"X:T\"")));
    command(r, "RUN");
    CHECK_EQ(r.line("expect 42"), std::string("done\n"));
    const std::string file = (folder.path() / "Mine.floppy.yaml").generic_string();
    CHECK(has(r.line("saveas { place: floppy, as: live, file: " + file + " }"), "done"));
    const std::string text = fileText(folder, "Mine.floppy.yaml");
    CHECK(text.rfind("# Calc-U-1600 floppy disk image\nformat: sharp-floppy\nformat-version: 3\n", 0) == 0);
    calcu::media::FloppyFile disk;
    std::string error;
    CHECK(calcu::media::parseFloppyFile(text, &disk, &error));
    std::array<SdeDirEntry, SDE_DISK_MAX_ENTRIES> e{};
    std::size_t count = 0;
    CHECK(disk.image.size() == 0x20000 &&
          sde_disk_list(disk.image.data(), 0x10000, e.data(), e.size(), &count, nullptr) == SDE_OK);
    CHECK(count == 1 && std::string(e[0].name) == "T.BAS");
}

// Two drives with a disk each: COPY X: to Y: at once, no disk change asked;
// INIT empties the side in Y: only.
TEST(ce140f_rom_floppy_two_drives) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!readyFloppy(r, true)) return;
    program(r, {"10 PRINT 1"});
    CHECK(ok(command(r, "SAVE \"X:A\"")));
    const std::string copied = command(r, "COPY \"X:A.BAS\" TO \"Y:B.BAS\"");
    CHECK(ok(copied) && !has(copied, "INSERT"));
    CHECK(has(command(r, "FILES \"Y:\""), "B       .BAS"));
    r.line("key enter");
    r.line("wait");
    CHECK(ok(command(r, "INIT \"Y:\"")));
    CHECK(has(command(r, "DSKF(2)"), "62464"));
    CHECK(has(command(r, "DSKF(1)"), "61952"));
}

// An empty side: after INIT, FILES "X:" (the ROM sends X:*.*) counts 0 and
// ends without an error; DSKF(1) is the whole side; DSKF of a string is
// the ROM's own ERROR 9, before any frame.
TEST(ce140f_rom_floppy_empty_side) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!readyFloppy(r)) return;
    CHECK(ok(command(r, "INIT \"X:\"")));
    CHECK(ok(command(r, "FILES \"X:\"")));
    CHECK(ok(command(r, "FILES")));
    CHECK(has(command(r, "DSKF(1)"), "62464"));
    CHECK(has(command(r, "DSKF \"X:\""), "ERROR 9"));
}

// The CE-140F and the host drive together: X: is the CE-140F's disk, Y: the
// folder. COPY between them runs at once; the CE-140F's Y: takes no disk
// while the folder is Y:, and its disk there is Y: again once the host
// drive goes. Without the CE-140F the folder is X: again.
TEST(ce140f_rom_floppy_and_host_drive) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    TempFolder folder("c1403-ce140f-and-host");
    Run r;
    if (!readyFloppy(r, true)) return;
    program(r, {"10 PRINT 7*6"});
    CHECK(ok(command(r, "SAVE \"Y:K\"")));   // on the Y: disk, before the host drive
    CHECK_EQ(r.line("host-drive " + folder.str()), std::string("done\n"));
    CHECK(has(r.line("floppy { name: Formatted, place: floppy-y }"), "Y: is the host drive."));
    CHECK(ok(command(r, "SAVE \"X:A\"")));
    CHECK(!fs::exists(folder.path() / "A.BAS"));
    CHECK(ok(command(r, "SAVE \"Y:B\"")));
    CHECK(fs::exists(folder.path() / "B.BAS"));
    const std::string copied = command(r, "COPY \"X:A.BAS\" TO \"Y:C.BAS\"");
    CHECK(ok(copied) && !has(copied, "INSERT"));
    CHECK(fs::exists(folder.path() / "C.BAS"));
    CHECK(has(command(r, "FILES \"X:\""), "A       .BAS"));
    r.line("key enter");
    r.line("wait");
    CHECK(has(command(r, "INIT \"Y:\""), "ERROR"));   // never a folder
    CHECK_EQ(r.line("host-drive off"), std::string("done\n"));
    CHECK(has(command(r, "FILES \"Y:\""), "K       .BAS"));   // the Y: disk again
    r.line("key enter");
    r.line("wait");
    CHECK_EQ(r.line("host-drive " + folder.str()), std::string("done\n"));
    CHECK_EQ(r.line("detach disk-drive"), std::string("done\n"));
    program(r, {});
    CHECK(ok(command(r, "LOAD \"X:B\"")));   // the folder is X: again
    command(r, "RUN");
    CHECK_EQ(r.line("expect 42"), std::string("done\n"));
}

// The PC-1360 on the same wire, its disk commands in bank 5:
// on the host drive SAVE and LOAD; on the CE-140F's disk SAVE, DSKF less
// one cluster, FILES and LOAD. Its MODE key goes between RUN and PRO.
TEST(ce140f_rom_pc1360) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::kNoPc1360Roms);
    const auto program1360 = [](Run& r, const char* line) {
        mode(r, "PRO", "mode");
        command(r, "NEW");
        if (line) command(r, line);
        mode(r, "RUN", "mode");
    };
    {
        TempFolder folder("c1360-host-drive");
        Run r;
        if (!c1403::test::ready(r, c1403::kPc1360)) return;
        CHECK_EQ(r.line("host-drive " + folder.str()), std::string("done\n"));
        program1360(r, "10 PRINT 7*6");
        CHECK(ok(command(r, "SAVE \"X:T\"")));
        CHECK(fs::exists(folder.path() / "T.BAS"));
        program1360(r, nullptr);
        CHECK(ok(command(r, "LOAD \"X:T\"")));
        command(r, "RUN");
        CHECK_EQ(r.line("expect 42"), std::string("done\n"));
    }
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1360)) return;
    CHECK_EQ(r.line("attach disk-drive CE-140F"), std::string("done\n"));
    CHECK_EQ(r.line("floppy { name: Formatted }"), std::string("done\n"));
    CHECK(has(command(r, "DSKF 1"), "62464"));
    r.line("key cls");
    program1360(r, "10 PRINT 7*6");
    CHECK(ok(command(r, "SAVE \"X:T\"")));
    CHECK(has(command(r, "DSKF 1"), "61952"));
    r.line("key cls");
    // FILES's list takes keys: ENTER after it (command's) would leave it.
    r.line("type FILES");
    r.line("wait");
    CHECK(has(r.line("display-text"), "T       .BAS"));
    r.line("key cls");
    r.line("wait");
    program1360(r, nullptr);
    CHECK(ok(command(r, "LOAD \"X:T\"")));
    command(r, "RUN");
    CHECK_EQ(r.line("expect 42"), std::string("done\n"));
}

// The PC-1460 (harness only), a PC-1403 to the drive: SAVE and LOAD on the
// host drive and on the CE-140F's disk.
TEST(ce140f_rom_pc1460) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1460), c1403::test::kNoPc1460Roms);
    TempFolder folder("c1460-host-drive");
    for (const bool host : {true, false}) {
        Run r;
        if (!c1403::test::ready(r, c1403::kPc1460)) return;
        if (host) {
            CHECK_EQ(r.line("host-drive " + folder.str()), std::string("done\n"));
        } else {
            CHECK_EQ(r.line("attach disk-drive CE-140F"), std::string("done\n"));
            CHECK_EQ(r.line("floppy { name: Formatted }"), std::string("done\n"));
        }
        program(r, {"10 PRINT 7*6"});
        CHECK(ok(command(r, "SAVE \"X:T\"")));
        if (host) CHECK(fs::exists(folder.path() / "T.BAS"));
        program(r, {});
        CHECK(ok(command(r, "LOAD \"X:T\"")));
        command(r, "RUN");
        CHECK_EQ(r.line("expect 42"), std::string("done\n"));
    }
}
