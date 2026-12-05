// The cassette's building blocks: peripherals/TapeDeck.hpp (the recorder an
// interface drives) and formats/Wav.hpp's reader. Synthetic only: the
// products' CSAVE/CLOAD tests drive the real ROMs.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "formats/Wav.hpp"
#include "peripherals/TapeDeck.hpp"
#include "TestHarness.hpp"

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kCpuHz = 3580000.0; // PC-1600 T-states

std::string tempPath(const char* name) {
    return (std::filesystem::temp_directory_path() / name).string();
}

bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

void writeBytes(const std::string& path, const std::vector<uint8_t>& bytes) {
    FILE* f = std::fopen(path.c_str(), "wb");
    std::fwrite(bytes.data(), 1, bytes.size(), f);
    std::fclose(f);
}

// A RIFF/WAVE file with an arbitrary fmt chunk -- for the encodings
// calcu::peripherals::writeWavFile() doesn't produce.
std::vector<uint8_t> wavBytes(uint16_t format, uint16_t channels, uint32_t rate, uint16_t bits,
                              const std::vector<uint8_t>& data) {
    std::vector<uint8_t> b;
    auto put = [&](const char* s) { b.insert(b.end(), s, s + 4); };
    auto u16 = [&](uint16_t v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); };
    auto u32 = [&](uint32_t v) { u16(uint16_t(v)); u16(uint16_t(v >> 16)); };
    put("RIFF"); u32(uint32_t(4 + 8 + 16 + 8 + 8 + 2 + data.size()));
    put("WAVE");
    put("LIST"); u32(2); u16(0); // an unrelated chunk the reader must skip
    put("fmt "); u32(16);
    u16(format); u16(channels); u32(rate);
    u32(rate * channels * (bits / 8)); u16(uint16_t(channels * (bits / 8))); u16(bits);
    put("data"); u32(uint32_t(data.size()));
    b.insert(b.end(), data.begin(), data.end());
    return b;
}

// Level changes of the deck's input line while playing, in CPU cycles.
std::vector<uint64_t> inputEdges(calcu::peripherals::TapeDeck& deck, uint64_t totalCycles, uint64_t step = 20) {
    std::vector<uint64_t> edges;
    bool level = deck.inputLevel();
    for (uint64_t t = 0; t < totalCycles; t += step) {
        deck.advance(step);
        const bool now = deck.inputLevel();
        if (now != level) edges.push_back(t + step);
        level = now;
    }
    return edges;
}

// Samples of an FSK tone: `cycles` full periods at `hz`, sine or square.
void appendTone(std::vector<float>& out, int rate, double hz, int cycles, double amplitude, bool square,
                double offset = 0.0) {
    const int n = static_cast<int>(std::lround(cycles * rate / hz));
    for (int i = 0; i < n; ++i) {
        const double s = std::sin(2.0 * kPi * hz * i / rate);
        out.push_back(float(offset + amplitude * (square ? (s >= 0 ? 1.0 : -1.0) : s)));
    }
}

TEST(testWavRoundTrip16) {
    const std::string path = tempPath("calcu_tape_rt16.wav");
    std::vector<int16_t> samples = {0, 1000, -1000, 32767, -32768, 12345};
    CHECK(calcu::peripherals::writeWavFile(path, samples, 44100));
    calcu::formats::WavData wav;
    std::string error;
    CHECK(calcu::peripherals::readWavFile(path, wav, error));
    CHECK(wav.sampleRate == 44100);
    CHECK(wav.samples.size() == samples.size());
    for (size_t i = 0; i < samples.size() && i < wav.samples.size(); ++i)
        CHECK(near(wav.samples[i], samples[i] / 32768.0, 1e-6));
    std::filesystem::remove(path);
}

TEST(testWavEncodings) {
    const std::string path = tempPath("calcu_tape_enc.wav");
    calcu::formats::WavData wav;
    std::string error;

    // 8-bit unsigned stereo: mixed down, 0x80 is silence.
    writeBytes(path, wavBytes(1, 2, 48000, 8, {0x80, 0x80, 0xFF, 0x01, 0xC0, 0xC0}));
    CHECK(calcu::peripherals::readWavFile(path, wav, error));
    CHECK(wav.samples.size() == 3);
    if (wav.samples.size() == 3) {
        CHECK(near(wav.samples[0], 0.0, 1e-6));
        CHECK(near(wav.samples[1], 0.0, 1e-6)); // +127 and -127 cancel
        CHECK(near(wav.samples[2], 0.5, 1e-6));
    }

    // 24-bit mono, negative full scale.
    writeBytes(path, wavBytes(1, 1, 22050, 24, {0x00, 0x00, 0x80, 0x00, 0x00, 0x40}));
    CHECK(calcu::peripherals::readWavFile(path, wav, error));
    CHECK(wav.sampleRate == 22050);
    if (wav.samples.size() == 2) {
        CHECK(near(wav.samples[0], -1.0, 1e-6));
        CHECK(near(wav.samples[1], 0.5, 1e-6));
    }

    // 32-bit float.
    const float f = -0.25f;
    std::vector<uint8_t> fdata(4);
    std::memcpy(fdata.data(), &f, 4);
    writeBytes(path, wavBytes(3, 1, 48000, 32, fdata));
    CHECK(calcu::peripherals::readWavFile(path, wav, error));
    CHECK(wav.samples.size() == 1 && near(wav.samples[0], -0.25, 1e-6));

    // Unsupported: ADPCM.
    writeBytes(path, wavBytes(2, 1, 48000, 4, {0, 0}));
    CHECK(!calcu::peripherals::readWavFile(path, wav, error));
    CHECK(!error.empty());

    // Not a WAV at all.
    writeBytes(path, {'h', 'e', 'l', 'l', 'o'});
    CHECK(!calcu::peripherals::readWavFile(path, wav, error));
    CHECK(!calcu::peripherals::readWavFile(tempPath("calcu_tape_missing.wav"), wav, error));
    std::filesystem::remove(path);
}

// A noisy, offset, 8-bit-like FSK burst plays back as clean edges at the
// tone's half periods; the silence after it doesn't toggle the line.
TEST(testPlayFsk) {
    const int rate = 44100;
    std::vector<float> s;
    appendTone(s, rate, 1270.0, 40, 0.0, true);        // leading silence (amplitude 0)
    appendTone(s, rate, 2540.0, 200, 0.6, false, 0.1); // sine with DC offset
    appendTone(s, rate, 1270.0, 100, 0.6, true, -0.1); // square
    for (size_t i = 0; i < s.size(); ++i) s[i] += float(0.005 * std::sin(i * 1.7)); // hiss
    const size_t toneEnd = s.size();
    appendTone(s, rate, 1000.0, 200, 0.0, true); // trailing silence
    for (size_t i = toneEnd; i < s.size(); ++i) s[i] += float(0.005 * std::sin(i * 1.7));

    calcu::peripherals::TapeDeck deck(kCpuHz);
    deck.loadForPlay(s, rate);
    CHECK(deck.mode() == calcu::peripherals::TapeDeck::Mode::Play);
    deck.setMotor(true);
    const uint64_t total = static_cast<uint64_t>(double(s.size()) / rate * kCpuHz);
    const auto edges = inputEdges(deck, total);

    // Half periods, in seconds, measured from consecutive edges.
    int highTone = 0, lowTone = 0, other = 0;
    for (size_t i = 1; i < edges.size(); ++i) {
        const double half = (edges[i] - edges[i - 1]) / kCpuHz;
        if (near(half, 0.5 / 2540.0, 0.5 / 2540.0 * 0.2)) ++highTone;
        else if (near(half, 0.5 / 1270.0, 0.5 / 1270.0 * 0.2)) ++lowTone;
        else ++other;
    }
    CHECK(highTone >= 390);
    CHECK(lowTone >= 195);
    CHECK(other <= 3); // the transitions between tones and silence
    // Nothing toggles once the tone has stopped.
    const uint64_t toneEndCycles = static_cast<uint64_t>(double(toneEnd) / rate * kCpuHz);
    CHECK(!edges.empty() && edges.back() <= toneEndCycles + 2000);
    CHECK(deck.atEnd());
}

// Motor off: the tape doesn't move and nothing is recorded.
TEST(testMotorGating) {
    calcu::peripherals::TapeDeck deck(kCpuHz);
    std::vector<float> s;
    appendTone(s, 48000, 1200.0, 50, 0.8, true);
    deck.loadForPlay(s, 48000);
    deck.advance(1000000);
    CHECK(deck.positionSeconds() == 0.0);
    deck.setMotor(true);
    deck.advance(358000);
    CHECK(near(deck.positionSeconds(), 0.1, 1e-9));
    deck.setMotor(false);
    deck.advance(358000);
    CHECK(near(deck.positionSeconds(), 0.1, 1e-9));

    deck.armRecord("");
    CHECK(deck.positionSeconds() == 0.0);
    deck.advance(1000000);
    CHECK(deck.recording().empty());
}

// Toggle the output line at `hz` for `seconds`, in CPU cycles.
void driveTone(calcu::peripherals::TapeDeck& deck, double hz, double seconds) {
    const double half = kCpuHz / hz / 2.0;
    const int halves = static_cast<int>(std::lround(seconds * hz * 2.0));
    double carry = 0.0;
    bool level = true;
    for (int i = 0; i < halves; ++i) {
        deck.setOutputLevel(level);
        carry += half;
        const uint64_t whole = static_cast<uint64_t>(carry);
        carry -= double(whole);
        deck.advance(whole);
        level = !level;
    }
}

int zeroCrossings(const std::vector<int16_t>& s, size_t from, size_t to) {
    int n = 0;
    for (size_t i = from + 1; i < to && i < s.size(); ++i)
        if ((s[i - 1] < 0) != (s[i] < 0)) ++n;
    return n;
}

// Recording: 48 kHz PCM of the line at the right pitch, only while the
// motor runs; eject() writes a WAV that reads back the same.
TEST(testRecord) {
    const std::string path = tempPath("calcu_tape_rec.wav");
    calcu::peripherals::TapeDeck deck(kCpuHz);
    deck.armRecord(path);
    deck.setMotor(true);
    driveTone(deck, 3000.0, 0.5);
    deck.setMotor(false);
    driveTone(deck, 1200.0, 0.5); // motor off: not on the tape
    deck.setMotor(true);
    driveTone(deck, 1200.0, 0.5);
    const auto& rec = deck.recording();
    CHECK(near(double(rec.size()), 48000.0, 2.0));
    // ~3000 Hz in the first half second, ~1200 Hz in the second.
    CHECK(near(zeroCrossings(rec, 1000, 24000), 2 * 3000 * 23000 / 48000.0, 10));
    CHECK(near(zeroCrossings(rec, 25000, 48000), 2 * 1200 * 23000 / 48000.0, 10));
    int16_t peak = 0;
    for (int16_t v : rec) peak = std::max<int16_t>(peak, static_cast<int16_t>(std::abs(v)));
    CHECK(peak > 13000 && peak < 32767);

    CHECK(deck.eject());
    CHECK(deck.mode() == calcu::peripherals::TapeDeck::Mode::Empty);
    calcu::formats::WavData wav;
    std::string error;
    CHECK(calcu::peripherals::readWavFile(path, wav, error));
    CHECK(wav.sampleRate == calcu::peripherals::TapeDeck::kRecordSampleRate);
    CHECK(wav.samples.size() == deck.recording().size());
    std::filesystem::remove(path);

    // A recording that can't be written reports it: at eject, and from a
    // motor stop through takeLastError(), once.
    calcu::peripherals::TapeDeck bad(kCpuHz);
    bad.armRecord("/nonexistent-dir/x.wav");
    bad.setMotor(true);
    driveTone(bad, 1200.0, 0.1);
    std::string why;
    CHECK(!bad.eject(&why));
    CHECK(why.find("/nonexistent-dir/x.wav: ") != std::string::npos);   // the path and the system's reason
    bad.armRecord("/nonexistent-dir/x.wav");
    bad.setMotor(true);
    driveTone(bad, 1200.0, 0.1);
    bad.setMotor(false);
    CHECK(!bad.takeLastError().empty());
    CHECK(bad.takeLastError().empty());
}

// The WAV is saved whenever the motor stops; a later CSAVE on the same tape
// appends and saves again; Eject then only un-arms.
TEST(testAutoSaveOnMotorOff) {
    const std::string path = tempPath("calcu_tape_autosave.wav");
    std::filesystem::remove(path);
    calcu::peripherals::TapeDeck deck(kCpuHz);
    deck.armRecord(path);
    deck.setMotor(true);
    driveTone(deck, 3000.0, 0.25);
    CHECK(!std::filesystem::exists(path)); // still recording
    deck.setMotor(false);
    calcu::formats::WavData wav;
    std::string error;
    CHECK(calcu::peripherals::readWavFile(path, wav, error));
    const size_t first = wav.samples.size();
    CHECK(first > 11000 && first == deck.recording().size());

    // No new data: a motor stop doesn't rewrite the file.
    const auto stamp = std::filesystem::last_write_time(path);
    std::filesystem::last_write_time(path, stamp - std::chrono::hours(1));
    deck.setMotor(true);
    deck.setMotor(false);
    CHECK(std::filesystem::last_write_time(path) == stamp - std::chrono::hours(1));

    // The next CSAVE appends.
    deck.setMotor(true);
    driveTone(deck, 1200.0, 0.25);
    deck.setMotor(false);
    CHECK(calcu::peripherals::readWavFile(path, wav, error));
    CHECK(wav.samples.size() > first + 11000 && wav.samples.size() == deck.recording().size());

    // Eject only un-arms: nothing left to write.
    std::filesystem::last_write_time(path, stamp - std::chrono::hours(2));
    CHECK(deck.eject());
    CHECK(std::filesystem::last_write_time(path) == stamp - std::chrono::hours(2));
    CHECK(deck.takeLastError().empty());
    std::filesystem::remove(path);
}

// A line already parked high (or low) when the motor starts records as
// silence, not a click.
TEST(testRecordStartsQuiet) {
    for (bool level : {true, false}) {
        calcu::peripherals::TapeDeck deck(kCpuHz);
        deck.armRecord("");
        deck.setOutputLevel(level);
        deck.setMotor(true);
        deck.advance(static_cast<uint64_t>(0.05 * kCpuHz));
        int16_t peak = 0;
        for (int16_t v : deck.recording()) peak = std::max<int16_t>(peak, static_cast<int16_t>(std::abs(v)));
        CHECK(!deck.recording().empty());
        CHECK(peak < 100);
    }
    // A tone already running when the motor starts records at its normal
    // level from the first cycle, without the blocker's start-up swing.
    calcu::peripherals::TapeDeck deck(kCpuHz);
    deck.armRecord("");
    deck.setMotor(true);
    driveTone(deck, 2539.0, 0.05);
    int16_t peak = 0;
    for (int16_t v : deck.recording()) peak = std::max<int16_t>(peak, static_cast<int16_t>(std::abs(v)));
    CHECK(peak > 13000 && peak < 17000); // ~0.45 of full scale, flat-topped
}

// What one deck records, another plays back with the same edge timing.
TEST(testRecordThenPlay) {
    calcu::peripherals::TapeDeck rec(kCpuHz);
    rec.armRecord("");
    rec.setMotor(true);
    driveTone(rec, 1200.0, 0.2);
    driveTone(rec, 3000.0, 0.2);

    std::vector<float> samples;
    for (int16_t v : rec.recording()) samples.push_back(v / 32768.0f);
    calcu::peripherals::TapeDeck play(kCpuHz);
    play.loadForPlay(samples, calcu::peripherals::TapeDeck::kRecordSampleRate);
    play.setMotor(true);
    const auto edges = inputEdges(play, static_cast<uint64_t>(0.4 * kCpuHz));
    int slow = 0, fast = 0;
    for (size_t i = 1; i < edges.size(); ++i) {
        const double half = (edges[i] - edges[i - 1]) / kCpuHz;
        // One 48 kHz sample is ~75 T-states of jitter on each edge.
        if (near(half, 0.5 / 1200.0, 2.0 / 48000.0)) ++slow;
        else if (near(half, 0.5 / 3000.0, 2.0 / 48000.0)) ++fast;
    }
    CHECK(slow >= 470);
    CHECK(fast >= 1190);
}

} // namespace
