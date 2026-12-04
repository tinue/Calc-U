#include "formats/Wav.hpp"

#include <algorithm>
#include <cstring>

namespace calcu::formats {

std::vector<std::uint8_t> wavMono16Header(int sampleRate, std::size_t samples) {
    std::vector<std::uint8_t> out;
    out.reserve(44);
    auto raw = [&out](const char* s) { out.insert(out.end(), s, s + 4); };
    auto u32 = [&out](std::uint32_t v) {
        for (int i = 0; i < 4; ++i) out.push_back(std::uint8_t(v >> (8 * i)));
    };
    auto u16 = [&out](std::uint16_t v) {
        out.push_back(std::uint8_t(v));
        out.push_back(std::uint8_t(v >> 8));
    };
    const auto dataBytes = static_cast<std::uint32_t>(samples * 2);
    raw("RIFF");
    u32(36 + dataBytes);
    raw("WAVE");
    raw("fmt ");
    u32(16);                                         // fmt chunk size
    u16(1);                                          // PCM
    u16(1);                                          // mono
    u32(static_cast<std::uint32_t>(sampleRate));
    u32(static_cast<std::uint32_t>(sampleRate) * 2);  // byte rate
    u16(2);                                          // block align
    u16(16);                                         // bits per sample
    raw("data");
    u32(dataBytes);
    return out;
}

std::vector<std::uint8_t> wavMono16Bytes(const std::vector<std::int16_t>& samples, int sampleRate) {
    std::vector<std::uint8_t> out = wavMono16Header(sampleRate, samples.size());
    out.reserve(44 + samples.size() * 2);
    for (std::int16_t s : samples) {
        out.push_back(std::uint8_t(std::uint16_t(s)));
        out.push_back(std::uint8_t(std::uint16_t(s) >> 8));
    }
    return out;
}

bool readWavBytes(const std::vector<std::uint8_t>& bytes, WavData& out, std::string& error) {
    auto u16 = [&](std::size_t at) { return std::uint16_t(bytes[at] | bytes[at + 1] << 8); };
    auto u32 = [&](std::size_t at) { return std::uint32_t(u16(at)) | std::uint32_t(u16(at + 2)) << 16; };
    if (bytes.size() < 12 || std::memcmp(&bytes[0], "RIFF", 4) != 0 || std::memcmp(&bytes[8], "WAVE", 4) != 0) {
        error = "not a RIFF/WAVE file";
        return false;
    }
    std::uint16_t format = 0, channels = 0, bits = 0;
    std::uint32_t rate = 0;
    std::size_t dataAt = 0, dataSize = 0;
    for (std::size_t at = 12; at + 8 <= bytes.size();) {
        const std::uint32_t size = u32(at + 4);
        const std::size_t body = at + 8;
        if (std::memcmp(&bytes[at], "fmt ", 4) == 0 && size >= 16 && body + size <= bytes.size()) {
            format = u16(body);
            channels = u16(body + 2);
            rate = u32(body + 4);
            bits = u16(body + 14);
            if (format == 0xFFFE && size >= 26) format = u16(body + 24); // subformat GUID's first two bytes
        } else if (std::memcmp(&bytes[at], "data", 4) == 0) {
            dataAt = body;
            dataSize = std::min<std::size_t>(size, bytes.size() - body); // tolerate a truncated last chunk
        }
        at = body + size + (size & 1);
    }
    const bool isFloat = format == 3 && bits == 32;
    const bool isPcm = format == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32);
    if (!isFloat && !isPcm) { error = "unsupported WAV encoding (PCM 8/16/24/32-bit or float 32-bit only)"; return false; }
    if (channels == 0 || rate == 0 || dataAt == 0) { error = "WAV file has no audio data"; return false; }

    const std::size_t frameBytes = std::size_t(channels) * (bits / 8);
    const std::size_t frames = dataSize / frameBytes;
    out.sampleRate = static_cast<int>(rate);
    out.samples.assign(frames, 0.0f);
    for (std::size_t i = 0; i < frames; ++i) {
        float sum = 0.0f;
        for (std::size_t c = 0; c < channels; ++c) {
            const std::uint8_t* p = &bytes[dataAt + i * frameBytes + c * (bits / 8)];
            float v;
            if (isFloat) {
                std::memcpy(&v, p, 4); // little-endian hosts only, like the writer
            } else if (bits == 8) {
                v = (float(p[0]) - 128.0f) / 128.0f; // 8-bit WAV is unsigned
            } else if (bits == 16) {
                v = float(std::int16_t(p[0] | p[1] << 8)) / 32768.0f;
            } else if (bits == 24) {
                const std::int32_t s = std::int32_t(std::uint32_t(p[0]) << 8 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 24) >> 8;
                v = float(s) / 8388608.0f;
            } else {
                v = float(std::int32_t(std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 | std::uint32_t(p[3]) << 24)) / 2147483648.0f;
            }
            sum += v;
        }
        out.samples[i] = sum / float(channels);
    }
    return true;
}

} // namespace calcu::formats
