#include "Program/ProgramFile.hpp"

#include <cstring>
#include <optional>

#include "sharpdx/sharpdx.h"

namespace c1403::program {

namespace {

std::string lastError(const char* fallback) {
    const char* e = sde_last_error();
    return e && *e ? std::string(e) : std::string(fallback);
}

std::vector<std::uint8_t> take(std::uint8_t* out, std::size_t len) {
    std::vector<std::uint8_t> v(out, out + len);
    sde_buf_free(out, len);
    return v;
}

// The program lines of `bytes`: an FF start marker dropped, then the lines
// up to an FF end marker or the end. Whether the lines are well formed
// (each [hi][lo][len][body][0D], the line number below FF00): nullopt if not.
std::optional<std::vector<std::uint8_t>> programLines(const std::vector<std::uint8_t>& bytes) {
    std::size_t at = !bytes.empty() && bytes[0] == 0xFF ? 1 : 0;
    const std::size_t from = at;
    while (at < bytes.size() && bytes[at] != 0xFF) {
        if (at + 3 > bytes.size()) return std::nullopt;
        const std::size_t end = at + 3 + bytes[at + 2];
        if (bytes[at + 2] == 0 || end > bytes.size() || bytes[end - 1] != 0x0D) return std::nullopt;
        at = end;
    }
    // After the end marker nothing but FF (the area a program image may
    // carry behind it).
    for (std::size_t i = at; i < bytes.size(); ++i)
        if (bytes[i] != 0xFF) return std::nullopt;
    return std::vector<std::uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(from),
                                     bytes.begin() + static_cast<std::ptrdiff_t>(at));
}

bool detokenizes(const std::vector<std::uint8_t>& lines) {
    std::uint8_t* out = nullptr;
    std::size_t len = 0;
    if (sde_detokenize(SDE_DEVICE_PC1403, lines.data(), lines.size(), SDE_LINE_ENDING_LF, &out, &len) != SDE_OK)
        return false;
    sde_buf_free(out, len);
    return true;
}

}  // namespace

std::string holds(const std::string& token) {
    if (token == "text") return "plain text";
    if (token.starts_with("wav")) return "a cassette recording";
    if (token == "basic-pc1500" || token == "ml-lh5801") return "a PC-1500 file (CE-158 header)";
    if (token == "basic-pc1600" || token == "ml-z80") return "a PC-1600 file";
    if (token.starts_with("reserve")) return "a PC-1500 Reserve Area";
    if (token.starts_with("variables")) return "PC-1500 variables";
    return token;
}

ProgramFile read(const std::vector<std::uint8_t>& bytes, Wanted wanted) {
    ProgramFile f;
    const bool code = wanted == Wanted::Code;
    SdeFileInfo fi{};
    if (sde_file_info(bytes.data(), bytes.size(), &fi) != SDE_OK || fi.kind == nullptr) {
        f.kind = Kind::Other;
        f.refusal = "The file cannot be read (" + lastError("libsharpdx gave no reason") + ").";
        return f;
    }
    f.token = fi.kind;
    if (f.token == "empty") {
        f.refusal = "The file is empty.";
        return f;
    }
    if (f.token == "basic-ascii") {
        f.kind = Kind::Listing;
        if (code) {
            f.refusal = "This is a BASIC listing, not machine code.";
            return f;
        }
        std::uint8_t* out = nullptr;
        std::size_t len = 0;
        if (sde_tokenize(SDE_DEVICE_PC1403, /*with_header=*/0, SDE_SEGMENT_MARKER_MEMORY, nullptr, bytes.data(),
                         bytes.size(), &out, &len) != SDE_OK) {
            f.refusal = "The listing does not tokenize: " + lastError("no reason given") + ".";
            return f;
        }
        f.payload = take(out, len);
        return f;
    }
    if (f.token == "basic-pc1403" || f.token == "ml-sc61860") {
        f.kind = f.token == "ml-sc61860" ? Kind::TapeCode : Kind::TapeBasic;
        if (code != (f.kind == Kind::TapeCode)) {
            f.refusal = code ? "This is a PC-1403 BASIC tape image, not machine code."
                             : "This is a PC-1403 machine-code tape image (CSAVE M), not a BASIC program.";
            return f;
        }
        SdeTapeImage t{};
        if ((fi.problems & SDE_PROBLEM_FATAL) != 0 || sde_tape_image_info(bytes.data(), bytes.size(), &t) != SDE_OK) {
            f.refusal = "The tape image is damaged: " + lastError("a checksum or the length does not match") + ".";
            f.damaged = true;
            return f;
        }
        std::uint8_t* out = nullptr;
        std::size_t len = 0;
        if (sde_payload(bytes.data(), bytes.size(), &out, &len) != SDE_OK) {
            f.refusal = "The tape image is damaged: " + lastError("its payload cannot be read") + ".";
            f.damaged = true;
            return f;
        }
        f.payload = take(out, len);
        f.name = std::string(t.name, strnlen(t.name, sizeof t.name));
        f.hasPassword = t.tape_id == 0x71;
        f.password = std::string(t.password, strnlen(t.password, sizeof t.password));
        f.startAddress = static_cast<std::uint16_t>(t.start_addr);
        if (f.kind == Kind::TapeBasic) {
            auto lines = programLines(f.payload);
            if (!lines) {
                f.refusal = "The tape image's program lines are damaged.";
                f.damaged = true;
                return f;
            }
            f.payload = std::move(*lines);
        }
        return f;
    }
    if (f.token == "raw" || f.token == "raw-lh5801" || f.token == "raw-z80") {
        f.kind = Kind::Headerless;
        if (code) {
            f.payload = bytes;
            return f;
        }
        auto lines = programLines(bytes);
        if (!lines || !detokenizes(*lines)) {
            f.refusal = "This is neither a BASIC listing, a PC-1403 tape image nor PC-1403 program lines.";
            return f;
        }
        f.payload = std::move(*lines);
        return f;
    }
    f.kind = Kind::Other;
    f.refusal = "This file holds " + holds(f.token) + (code ? ", not PC-1403 machine code." : ", not a PC-1403 BASIC program.");
    return f;
}

Listing listing(const std::vector<std::uint8_t>& programArea) {
    Listing l;
    std::uint8_t* out = nullptr;
    std::size_t len = 0;
    if (sde_detokenize(SDE_DEVICE_PC1403, programArea.data(), programArea.size(), SDE_LINE_ENDING_LF, &out, &len) !=
        SDE_OK) {
        l.error = lastError("the program lines do not de-tokenize");
        return l;
    }
    const std::string text(reinterpret_cast<const char*>(out), len);
    sde_buf_free(out, len);
    std::size_t from = 0;
    while (from < text.size()) {
        const std::size_t nl = text.find('\n', from);
        const std::size_t to = nl == std::string::npos ? text.size() : nl;
        l.lines.push_back(text.substr(from, to - from));
        from = to + 1;
    }
    l.ok = true;
    return l;
}

std::vector<std::uint8_t> tapeImage(const std::string& listingText, const std::string& name, std::string* error) {
    std::uint8_t* out = nullptr;
    std::size_t len = 0;
    const auto* in = reinterpret_cast<const std::uint8_t*>(listingText.data());
    if (sde_tokenize(SDE_DEVICE_PC1403, /*with_header=*/1, SDE_SEGMENT_MARKER_MEMORY, name.c_str(), in,
                     listingText.size(), &out, &len) != SDE_OK) {
        if (error) *error = lastError("the listing does not tokenize");
        return {};
    }
    return take(out, len);
}

}  // namespace c1403::program
