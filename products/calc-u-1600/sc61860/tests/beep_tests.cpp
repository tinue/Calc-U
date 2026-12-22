// The buzzer: the control port's BZ codes as a line (Sc61860Buzzer), and BEEP
// typed at the PC-1403H's prompt, its sound recorded by the harness's
// `audio` (a 16-bit mono WAV at 48 000 samples per second). BEEP n gives n
// tones of 4 kHz (5F = 30) of 12 ticks of 4339 cycles each (bank 09
// BEEP_STMT 5AFE, BEEP_DELAY 5B30: about 203 ms), with as long a pause
// between them. The ROM tests are skipped without roms/.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "Board/Board1403.hpp"
#include "Board/Sc61860Buzzer.hpp"
#include "HarnessRun1403.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "formats/Wav.hpp"
#include "testing/Files.hpp"
#include "testing/TempFolder.hpp"

namespace {

using c1403::Board1403;
using c1403::Sc61860Buzzer;
using c1403::test::has;
using c1403::test::mode;
using c1403::test::Run;

constexpr int kRate = 48000;
constexpr std::uint32_t kCycles = Board1403::kCyclesPerSecond;

// The edges of the line over `cycles` with `code` set, on a buzzer that
// makes sound.
std::uint64_t edgesOver(std::uint8_t code, std::uint64_t cycles) {
    Sc61860Buzzer b(kRate, kCycles);
    b.setCode(code, 0);
    b.advanceTo(cycles);
    return b.sampler()->edgeCount();
}

// The samples of a 16-bit mono WAV; empty if it cannot be read.
std::vector<std::int16_t> readWav(const std::string& path) {
    calcu::formats::WavData wav;
    std::string error;
    if (!calcu::formats::readWavBytes(calcu::testing::readBytes(path), wav, error)) return {};
    std::vector<std::int16_t> s;
    for (float v : wav.samples) s.push_back(static_cast<std::int16_t>(std::lround(v * 32768.0f)));
    return s;
}

// A stretch of sound: where it starts and ends (samples) and its rising
// edges, one a period (jumps: the DC blocker lets the levels drift), the
// first and the last of them.
struct Tone {
    std::size_t start, end;
    int rises = 0;
    std::size_t firstRise = 0, lastRise = 0;
    double ms() const { return (end - start) * 1000.0 / kRate; }
    double hz() const { return rises > 1 ? (rises - 1) / ((lastRise - firstRise) / double(kRate)) : 0.0; }
};

// The tones of `s`: loud stretches, split where 10 ms stay quiet. A tone's
// end carries the DC blocker's decay, a few milliseconds above kLoud.
std::vector<Tone> tones(const std::vector<std::int16_t>& s) {
    constexpr int kLoud = 5000;
    constexpr std::size_t kQuiet = kRate / 100;
    std::vector<Tone> out;
    std::size_t lastLoud = 0;
    bool in = false;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (std::abs(s[i]) < kLoud) continue;
        if (!in || i - lastLoud > kQuiet) {
            if (in) out.back().end = lastLoud + 1;
            out.push_back(Tone{i, i + 1});
            in = true;
        }
        lastLoud = i;
    }
    if (in) out.back().end = lastLoud + 1;
    for (Tone& t : out)
        for (std::size_t i = t.start + 1; i < t.end; ++i)
            if (s[i] - s[i - 1] > kLoud) {
                if (t.rises++ == 0) t.firstRise = i;
                t.lastRise = i;
            }
    return out;
}

// BEEP `n` typed in RUN mode on the PC-1403H, its sound.
std::vector<std::int16_t> beep(const std::string& n) {
    Run r;
    calcu::testing::TempFolder out("calcu1403-beep");
    const std::string wav = (out.path() / "beep.wav").string();
    if (!c1403::test::ready(r, c1403::kPc1403H) || !mode(r, "RUN")) return {};
    CHECK_EQ(r.line("audio " + wav), std::string("done\n"));
    r.line("type BEEP " + n);   // with its ENTER
    r.line("wait");
    CHECK(!has(r.line("display-text"), "ERROR"));
    r.line("wait 300ms");   // the line's last edge decays
    // A second `audio` completes the first file.
    CHECK_EQ(r.line("audio " + (out.path() / "after.wav").string()), std::string("done\n"));
    return readWav(wav);
}

} // namespace

// 011 is 4 kHz (an edge each 32 cycles), 010 2 kHz (each 64); 001 holds
// the line high, 000 low.
TEST(buzzer_codes) {
    CHECK_EQ(edgesOver(3, kCycles), std::uint64_t{8000});
    CHECK_EQ(edgesOver(2, kCycles), std::uint64_t{4000});
    CHECK(edgesOver(1, kCycles) <= 1);
    CHECK_EQ(edgesOver(0, kCycles), std::uint64_t{0});
    CHECK_EQ(edgesOver(5, kCycles), edgesOver(1, kCycles));
}

// 11x passes Xin through: the line follows it.
TEST(buzzer_xin_through) {
    Sc61860Buzzer b(kRate, kCycles);
    b.setCode(7, 0);
    CHECK(!b.level(10));
    b.setXin(true, 100);
    CHECK(b.level(100));
    b.setCode(3, 200);
    CHECK(b.toneOn());
}

// Without a sample rate the line is followed and no sound is made.
TEST(buzzer_without_sound) {
    Sc61860Buzzer b(0, kCycles);
    b.setCode(3, 0);
    b.advanceTo(kCycles);
    std::int16_t s[16];
    CHECK_EQ(b.take(s, 16), std::size_t{0});
    CHECK(b.sampler() == nullptr);
}

// The loudest sample of `s`.
static int loudest(const std::vector<std::int16_t>& s) {
    int most = 0;
    for (std::int16_t v : s) most = std::max(most, std::abs(int{v}));
    return most;
}

// The 11-pin port's device select holds Xout high: no sound, while the tap
// (the port) gets the level.
TEST(buzzer_select_is_silent) {
    for (int ms : {5, 80, 101}) {
        Sc61860Buzzer b(kRate, kCycles);
        std::uint64_t high = 0;
        b.setTap([&](bool level, std::uint64_t cycles) { high += level ? cycles : 0; });
        std::uint64_t at = kCycles / 20;
        for (int i = 0; i < 4; ++i) {   // 20 ms apart
            b.setCode(1, at);
            b.setCode(0, at += std::uint64_t{kCycles} * ms / 1000);
            at += kCycles / 50;
        }
        b.advanceTo(at);
        std::vector<std::int16_t> s(kRate);
        s.resize(b.take(s.data(), s.size()));
        CHECK(!s.empty());
        CHECK_EQ(loudest(s), 0);
        CHECK_EQ(high, 4 * (std::uint64_t{kCycles} * ms / 1000));
    }
}

// Machine code that toggles the level makes its tone: 1 kHz for 100 ms, all
// of it but the first edge.
TEST(buzzer_toggled_level_sounds) {
    Sc61860Buzzer b(kRate, kCycles);
    std::uint64_t at = kCycles / 20;
    for (int i = 0; i < 200; ++i) b.setCode(i % 2 ? 0 : 1, at += kCycles / 2000);
    b.advanceTo(at + kCycles / 10);
    CHECK_EQ(b.sampler()->edgeCount(), std::uint64_t{198});
    std::vector<std::int16_t> s(kRate);
    s.resize(b.take(s.data(), s.size()));
    CHECK(loudest(s) > 5000);
}

// The board: an OUTC with 30 starts the 4 kHz tone, 00 ends it; the
// machine is busy with the buzzer meanwhile.
TEST(buzzer_on_the_board) {
    Board1403 b(0x8000, kRate);
    b.outC(0x30);
    CHECK(b.buzzer().toneOn());
    b.elapse(25600);   // 100 ms
    b.outC(0x00);
    CHECK(!b.buzzer().toneOn());
    CHECK_EQ(b.buzzer().sampler()->edgeCount(), std::uint64_t{800});
}

// What the ROM does on the 11-pin port is not heard: leaving MEMORY ALL
// CLEAR O.K.?, printing, and the CE-140F's commands.
TEST(port_use_is_silent) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    calcu::testing::TempFolder out("calcu1403-port");
    const std::string wav = (out.path() / "port.wav").string();
    if (!c1403::test::coldBooted(r, c1403::kPc1403H)) return;
    CHECK_EQ(r.line("attach printer CE-126P"), std::string("done\n"));
    CHECK_EQ(r.line("attach disk-drive CE-140F"), std::string("done\n"));
    CHECK_EQ(r.line("floppy { name: Formatted }"), std::string("done\n"));
    CHECK_EQ(r.line("audio " + wav), std::string("done\n"));
    r.line("wait");
    r.line("key enter");
    r.line("wait");
    if (!mode(r, "PRO")) return;
    c1403::test::typeLines(r, {"10 LPRINT \"HI\""});
    if (!mode(r, "RUN")) return;
    c1403::test::command(r, "RUN");
    CHECK(has(r.line("paper text"), "HI"));
    CHECK(!has(c1403::test::command(r, "SAVE \"X:A\""), "ERROR"));
    CHECK_EQ(r.line("audio " + (out.path() / "after.wav").string()), std::string("done\n"));
    const std::vector<std::int16_t> s = readWav(wav);
    CHECK(s.size() > std::size_t{kRate});
    CHECK_EQ(loudest(s), 0);
}

// BEEP 1: one tone of about 203 ms at 4 kHz.
TEST(beep_one) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    const std::vector<Tone> t = tones(beep("1"));
    CHECK_EQ(t.size(), std::size_t{1});
    if (t.size() != 1) return;
    CHECK(std::abs(t[0].ms() - 203.4) < 8.0);
    CHECK(std::abs(t[0].hz() - 4000.0) < 10.0);
}

// BEEP 2: two tones, a pause of about as long between them.
TEST(beep_two) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    const std::vector<Tone> t = tones(beep("2"));
    CHECK_EQ(t.size(), std::size_t{2});
    if (t.size() != 2) return;
    for (const Tone& one : t) CHECK(std::abs(one.ms() - 203.4) < 8.0);
    const double pause = (t[1].start - t[0].end) * 1000.0 / kRate;
    CHECK(std::abs(pause - 203.4) < 8.0);
}

// BEEP with a negative count sounds nothing and shows no error.
TEST(beep_negative) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    CHECK(tones(beep("-1")).empty());
}

// BRK during a tone: the ROM's exit leaves no tone on (bank 09's
// annotation asks "tone left on?"); the prompt takes keys again.
TEST(idle_state_names_the_busy_buzzer_in_json) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    calcu::harness::RunOptions o;
    o.json = true;
    Run r(o);
    CHECK(r.server != nullptr);
    if (!r.server) return;
    r.line("model PC-1403H");
    r.line("cold-boot");
    r.line("wait");
    r.line("key enter");   // MEMORY ALL CLEAR O.K.?
    r.line("wait");
    CHECK(has(r.line("idle-state"), "\"busy\":[]"));
    r.line("key basic");
    r.line("wait 500ms");
    r.line("type BEEP 9");
    r.line("wait 300ms");
    const std::string during = r.line("idle-state");
    CHECK(has(during, "\"busy\":[\"the buzzer\"]"));
}

TEST(beep_brk_ends_the_tone) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    Run r;
    if (!c1403::test::ready(r, c1403::kPc1403H) || !mode(r, "RUN")) return;
    r.line("type BEEP 9");   // with its ENTER
    r.line("wait 300ms");   // in the first tone (it starts after 0.2 s)
    CHECK(has(r.line("idle-state"), "busy: the buzzer"));
    r.line("key brk");
    r.line("wait 100ms");
    const std::string after = r.line("idle-state");
    CHECK(has(after, "busy: nothing"));
    CHECK(has(after, "takes keys: yes"));
}
