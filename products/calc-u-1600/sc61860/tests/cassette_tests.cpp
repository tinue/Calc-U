// The CE-126P's cassette on the real ROM, through the harness: CSAVE records
// onto a tape (`tape record`) while the remote (select 10) runs the motor,
// 00 stops it; the tape, inserted as a cassette, loads by CLOAD, is checked
// by CLOAD?, keeps two files of which CLOAD takes the one named; CSAVE M and
// CLOAD M, PRINT# and INPUT#; MERGE; CSAVE without a CE-126P sounds and ends; CLOAD
// with no tape waits for a medium until BRK. The PC-1360 records and loads
// through its own ports.
#include <fstream>
#include <string>

#include "HarnessRun1403.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "testing/TempFolder.hpp"

using c1403::test::has;
using c1403::test::mode;
using c1403::test::Run;

namespace {

// A tape in a folder of its own: the sound `tape record` writes, and the
// cassette file that names it.
struct Tape {
    calcu::testing::TempFolder dir{"calcu1403-tape"};
    std::string wav() const { return (dir.path() / "tape.wav").string(); }
    std::string cassette() const { return (dir.path() / "tape.cassette.yaml").string(); }
};

// The PC-1403H with a CE-126P, cleared, in RUN mode, a blank tape recording
// into `t`.
bool recording(Run& r, const Tape& t) {
    if (!c1403::test::ready(r, c1403::kPc1403H)) return false;
    CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    CHECK_EQ(r.line("tape record " + t.wav()), std::string("done\n"));
    return mode(r, "RUN");
}

// The program typed in PRO mode; RUN mode again.
void program(Run& r, std::initializer_list<const char*> lines) {
    mode(r, "PRO");
    for (const char* l : lines) r.line(std::string("type ") + l);
    r.line("wait");
    mode(r, "RUN");
}

// The recording out of the cassette, written, and back in as a tape that plays.
void playBack(Run& r, const Tape& t) {
    CHECK_EQ(r.line("eject cassette"), std::string("done\n"));
    std::ofstream(t.cassette()) << "format: cassette\nformat-version: 1\ncassette-name: \"Tape\"\n"
                                   "audio: { file: tape.wav }\nposition: 0\n";
    CHECK_EQ(r.line("cassette { file: " + t.cassette() + " }"), std::string("done\n"));
}

// A direct command typed (`type` ends it with ENTER) and the display it
// leaves; an error shown is cleared after it is read.
std::string typed(Run& r, const std::string& text) {
    r.line("type " + text);
    r.line("wait");
    const std::string shown = r.line("display-text");
    if (has(shown, "ERROR")) {
        r.line("key cce");
        r.line("wait");
    }
    return shown;
}

void newProgram(Run& r) {
    mode(r, "PRO");
    typed(r, "NEW");
    mode(r, "RUN");
}

} // namespace

// CSAVE runs the motor for the leader and the file (about 8.5 s), stops it at
// the end; after NEW, CLOAD brings the program back and CLOAD? finds it the same.
TEST(cassette_csave_cload) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    Tape t;
    if (!recording(r, t)) return;
    program(r, {"10 PRINT 42", "20 END"});
    CHECK(!has(typed(r, "CSAVE \"A\""), "ERROR"));
    const std::string status = r.line("tape status");
    CHECK(has(status, "cassette: recording 8.") || has(status, "cassette: recording 9."));
    CHECK(has(status, "motor: off"));
    playBack(r, t);
    newProgram(r);
    CHECK_EQ(r.line("list-basic"), std::string("done\n"));
    CHECK(!has(typed(r, "CLOAD \"A\""), "ERROR"));
    CHECK_EQ(r.line("list-basic"), std::string("done 2\n10 PRINT 42\n20 END\n"));
    CHECK(has(r.line("tape status"), "motor: off"));
    playBack(r, t);   // rewound
    CHECK(!has(typed(r, "CLOAD? \"A\""), "ERROR"));
}

// Two files on one tape: CLOAD "B" passes over A and loads B.
TEST(cassette_cload_finds_the_named_file) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    Tape t;
    if (!recording(r, t)) return;
    program(r, {"10 PRINT 1"});
    typed(r, "CSAVE \"A\"");
    newProgram(r);
    program(r, {"10 PRINT 2"});
    typed(r, "CSAVE \"B\"");
    playBack(r, t);
    newProgram(r);
    CHECK(!has(typed(r, "CLOAD \"B\""), "ERROR"));
    CHECK_EQ(r.line("list-basic"), std::string("done 1\n10 PRINT 2\n"));
}

// MERGE puts the tape's program after the one in memory, as a block of its own.
TEST(cassette_merge) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    Tape t;
    if (!recording(r, t)) return;
    program(r, {"10 PRINT 2"});
    typed(r, "CSAVE \"B\"");
    playBack(r, t);
    newProgram(r);
    program(r, {"10 PRINT 1"});
    CHECK(!has(typed(r, "MERGE \"B\""), "ERROR"));
    // Two blocks: the one in memory, then the tape's, each with its line 10.
    CHECK_EQ(r.line("list-basic"), std::string("done 2\n10 PRINT 1\n10 PRINT 2\n"));
}

// CSAVE M of four bytes, the bytes cleared, CLOAD M puts them back.
TEST(cassette_csave_m_cload_m) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    Tape t;
    if (!recording(r, t)) return;
    typed(r, "POKE &8100,1,2,3,4");
    CHECK(!has(typed(r, "CSAVE M \"AB\";&8100,&8103"), "ERROR"));
    typed(r, "POKE &8100,0,0,0,0");
    playBack(r, t);
    CHECK(!has(typed(r, "CLOAD M \"AB\""), "ERROR"));
    CHECK(has(typed(r, "PEEK &8100*1000+PEEK &8101*100+PEEK &8102*10+PEEK &8103"), "1234."));
}

// PRINT# writes a variable's value to the tape, INPUT# reads it back.
TEST(cassette_print_input) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    Tape t;
    if (!recording(r, t)) return;
    typed(r, "A=57");
    CHECK(!has(typed(r, "PRINT# \"D\";A"), "ERROR"));
    typed(r, "A=0");
    playBack(r, t);
    CHECK(!has(typed(r, "INPUT# \"D\";A"), "ERROR"));
    CHECK(has(typed(r, "A"), "57."));
}

// Without a CE-126P the ROM still writes the tape: the buzzer sounds it and
// CSAVE ends, as on a PC-1403H without the unit. There is no recorder.
TEST(cassette_csave_without_ce126p) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1403H)) return;
    mode(r, "PRO");
    r.line("type 10 END");
    mode(r, "RUN");
    r.line("type CSAVE \"A\"");
    r.line("wait 2s");
    CHECK(has(r.line("idle-state"), "busy: the buzzer"));
    r.line("wait");
    const std::string after = r.line("idle-state");
    CHECK(has(after, "takes keys: yes"));
    CHECK(!has(r.line("display-text"), "ERROR"));
    CHECK(r.line("tape status").starts_with("refused"));
}

// CLOAD with no tape in: the ROM waits for a leader, the machine waits for a
// medium (`wait` ends, the cassette's place waits); BRK ends the search.
TEST(cassette_cload_waits_for_a_tape) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1403H)) return;
    CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    if (!mode(r, "RUN")) return;
    r.line("type CLOAD");
    r.line("wait");
    const std::string waiting = r.line("idle-state");
    CHECK(has(waiting, "takes keys: no"));
    CHECK(has(waiting, "waits: yes"));
    CHECK(has(r.line("media"), "\"place\":\"cassette\",\"kind\":\"cassette\",\"slot\":false,\"passThrough\":false,\"sides\":[],\"waits\":true"));
    r.line("key brk");
    r.line("wait");
    CHECK(has(r.line("idle-state"), "takes keys: yes"));
    CHECK(has(r.line("tape status"), "motor: off"));
}

// The PC-1402 and the PC-1421 (harness only) with a CE-126P: their remote
// (select 10 with XOUT alone) runs the motor through CSAVE; after NEW,
// CLOAD brings the program back.
TEST(cassette_pc1402_pc1421_csave_cload) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    for (const char* model : {"PC-1402", "PC-1421"}) {
        Run r;
        Tape t;
        if (!c1403::test::ready(r, model)) return;
        CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
        CHECK_EQ(r.line("tape record " + t.wav()), std::string("done\n"));
        mode(r, "PRO");
        c1403::test::typeLines(r, {"10 PRINT 42", "20 END"});
        mode(r, "RUN");
        CHECK(!has(typed(r, "CSAVE \"A\""), "ERROR"));
        const std::string status = r.line("tape status");
        CHECK(has(status, "cassette: recording 8."));
        CHECK(has(status, "motor: off"));
        playBack(r, t);
        newProgram(r);
        CHECK_EQ(r.line("list-basic"), std::string("done\n"));
        CHECK(!has(typed(r, "CLOAD \"A\""), "ERROR"));
        CHECK_EQ(r.line("list-basic"), std::string("done 2\n10 PRINT 42\n20 END\n"));
    }
}

// The PC-1360 drives the remote and the tape through its gate array's
// ports: CSAVE records for about 9 s and stops the motor; a fresh PC-1360
// loads it with CLOAD.
TEST(cassette_pc1360_csave_cload) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::kNoPc1360Roms);
    Tape t;
    {
        Run r;
        if (!c1403::test::ready(r, c1403::kPc1360)) return;
        CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
        CHECK_EQ(r.line("tape record " + t.wav()), std::string("done\n"));
        CHECK(r.done("key mode"));   // RUN -> PRO
        CHECK(r.done("wait"));
        CHECK(r.done("type 10 PRINT 42"));
        CHECK(r.done("type 20 END"));
        CHECK(r.done("wait"));
        CHECK(r.done("key mode"));
        CHECK(r.done("wait"));
        CHECK(!has(typed(r, "CSAVE \"A\""), "ERROR"));
        const std::string status = r.line("tape status");
        CHECK(has(status, "cassette: recording 8.") || has(status, "cassette: recording 9."));
        CHECK(has(status, "motor: off"));
    }
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1360)) return;
    CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    std::ofstream(t.cassette()) << "format: cassette\nformat-version: 1\ncassette-name: \"Tape\"\n"
                                   "audio: { file: tape.wav }\nposition: 0\n";
    CHECK_EQ(r.line("cassette { file: " + t.cassette() + " }"), std::string("done\n"));
    CHECK(!has(typed(r, "CLOAD \"A\""), "ERROR"));
    CHECK(r.done("key mode"));   // PRO: the last line, then the first
    CHECK(r.done("wait"));
    CHECK(r.done("key up"));
    CHECK(r.done("wait"));
    CHECK(has(r.line("display-text"), "20:END"));
    CHECK(r.done("key up"));
    CHECK(r.done("wait"));
    CHECK(has(r.line("display-text"), "10:PRINT 42"));
}

// The PC-1261 and the PC-1460 (harness only): CSAVE runs the motor, the
// PC-1261's with the line SEL1; a fresh machine loads the tape and runs it.
TEST(cassette_pc1261_pc1460_csave_cload) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1261), c1403::test::kNoPc1261Roms);
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1460), c1403::test::kNoPc1460Roms);
    struct Case {
        const char *model, *pro, *run;
    };
    for (const Case& c : {Case{c1403::kPc1261, "pro", "run"}, Case{c1403::kPc1460, "basic", "basic"}}) {
        Tape t;
        {
            Run r;
            if (!c1403::test::ready(r, c.model)) return;
            CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
            CHECK_EQ(r.line("tape record " + t.wav()), std::string("done\n"));
            CHECK(mode(r, "PRO", c.pro));
            c1403::test::typeLines(r, {"10 PRINT 42", "20 END"});
            CHECK(mode(r, "RUN", c.run));
            CHECK(!has(typed(r, "CSAVE \"A\""), "ERROR"));
            const std::string status = r.line("tape status");
            CHECK(has(status, "cassette: recording 8.") || has(status, "cassette: recording 10."));
            CHECK(has(status, "motor: off"));
        }
        Run r;
        if (!c1403::test::ready(r, c.model)) return;
        CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
        std::ofstream(t.cassette()) << "format: cassette\nformat-version: 1\ncassette-name: \"Tape\"\n"
                                       "audio: { file: tape.wav }\nposition: 0\n";
        CHECK_EQ(r.line("cassette { file: " + t.cassette() + " }"), std::string("done\n"));
        CHECK(mode(r, "RUN", c.run));
        CHECK(!has(typed(r, "CLOAD \"A\""), "ERROR"));
        CHECK(has(typed(r, "RUN"), "42."));
    }
}
