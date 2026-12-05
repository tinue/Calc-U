#include "harness/WavRecorder.hpp"
#include "files/Files.hpp"
#include "formats/Wav.hpp"
#include <filesystem>
#include <vector>

namespace calcu::harness {

bool WavRecorder::open(const std::string& path, int sampleRate, std::string* error) {
    close();
    out_.open(files::toPath(path), std::ios::binary | std::ios::trunc);
    if (!out_) {
        *error = "Cannot write the file " + path + ".";
        return false;
    }
    rate_ = sampleRate;
    samples_ = 0;
    header();
    return true;
}

void WavRecorder::header() {
    const std::vector<std::uint8_t> h = formats::wavMono16Header(rate_, samples_);
    out_.seekp(0);
    out_.write(reinterpret_cast<const char*>(h.data()), static_cast<std::streamsize>(h.size()));
}

void WavRecorder::write(std::span<const std::int16_t> mono) {
    if (!out_.is_open()) return;
    out_.seekp(0, std::ios::end);
    std::vector<char> bytes;   // little-endian, one write for the span
    bytes.reserve(mono.size() * 2);
    for (std::int16_t s : mono) {
        bytes.push_back(static_cast<char>(s & 0xFF));
        bytes.push_back(static_cast<char>((static_cast<std::uint16_t>(s) >> 8) & 0xFF));
    }
    out_.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    samples_ += mono.size();
}

void WavRecorder::close() {
    if (!out_.is_open()) return;
    header();
    out_.close();
}

} // namespace calcu::harness
