#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// RIFF/WAVE in memory: mono 16-bit PCM written (a buzzer's sound, a cassette
// recording, the harness's `audio`), and the common PCM and float encodings
// read (a cassette's sound, real recordings too).

namespace calcu::formats {

// The 44 bytes in front of `samples` mono 16-bit samples at `sampleRate`.
std::vector<std::uint8_t> wavMono16Header(int sampleRate, std::size_t samples);
// A whole file of them.
std::vector<std::uint8_t> wavMono16Bytes(const std::vector<std::int16_t>& samples, int sampleRate);

// Decoded WAV contents: the channels mixed down to mono, each sample
// scaled to -1..+1.
struct WavData {
    int sampleRate = 0;
    std::vector<float> samples;
};

// Integer PCM of 8, 16, 24 or 32 bits and 32-bit float, any rate and
// channel count (also WAVE_FORMAT_EXTENSIBLE with a PCM or float
// subformat). False with a reason in `error` for anything else.
bool readWavBytes(const std::vector<std::uint8_t>& bytes, WavData& out, std::string& error);

} // namespace calcu::formats
