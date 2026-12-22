#include "Program/ProgramFile.hpp"

#include <algorithm>
#include <cstring>
#include <span>
#include <optional>

namespace c1403::program {

using sharpdx::lastError;

namespace {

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

// The first of `keywords` in the tokenized `lines` where the machine would
// read it: in a run of letters left untokenized, outside strings, before
// REM (D7). Empty if there is none.
std::string unknownKeyword(const std::vector<std::uint8_t>& lines, std::span<const char* const> keywords) {
    constexpr std::uint8_t kRem = 0xD7;
    std::size_t at = 0;
    while (at + 3 <= lines.size()) {
        const std::size_t end = std::min(lines.size(), at + 3 + lines[at + 2]);
        bool quoted = false;
        std::string run;
        const auto check = [&]() -> std::string {
            for (const char* k : keywords)
                if (run.find(k) != std::string::npos) return k;
            run.clear();
            return {};
        };
        for (std::size_t i = at + 3; i < end; ++i) {
            const std::uint8_t b = lines[i];
            if (!quoted && b >= 'A' && b <= 'Z') {
                run += static_cast<char>(b);
                continue;
            }
            if (std::string k = check(); !k.empty()) return k;
            if (b == '"') quoted = !quoted;
            else if (!quoted && b == kRem) break;
        }
        if (std::string k = check(); !k.empty()) return k;
        at = end;
    }
    return {};
}

// The first abbreviation of `abbreviations` the listing `text` uses, with
// its dot: the letters before a dot, outside strings and before REM, end in
// one. Empty if there is none. Without tokenizing it cannot tell a keyword
// that merely ends so (PRINT. holds INT.): such a listing is refused too.
std::string unknownAbbreviation(const std::vector<std::uint8_t>& text, std::span<const char* const> abbreviations) {
    if (abbreviations.empty()) return {};
    std::string run;
    bool quoted = false, remark = false;
    for (const std::uint8_t b : text) {
        if (b == '\n' || b == '\r') {
            quoted = remark = false;
            run.clear();
            continue;
        }
        if (remark) continue;
        if (b == '"') quoted = !quoted;
        if (quoted) continue;
        const char c = static_cast<char>(b >= 'a' && b <= 'z' ? b - 'a' + 'A' : b);
        if (c >= 'A' && c <= 'Z') {
            run += c;
            remark = run.ends_with("REM");
            continue;
        }
        if (c == '.')
            for (const char* a : abbreviations)
                if (run.ends_with(a)) return std::string(a) + ".";
        run.clear();
    }
    return {};
}

}  // namespace

ProgramFile read(const std::vector<std::uint8_t>& bytes, Wanted wanted, const BasicDialect& basic) {
    const std::string machine = basic.machine;
    ProgramFile f;
    const bool code = wanted == Wanted::Code;
    const std::optional<SdeFileInfo> info = sharpdx::fileInfo(bytes);
    if (!info) {
        f.kind = Kind::Other;
        f.refusal = "The file cannot be read (" + lastError("libsharpdx gave no reason") + ").";
        return f;
    }
    const SdeFileInfo& fi = *info;
    f.token = fi.kind;
    if (f.token == "empty") {
        f.refusal = sharpdx::kEmptyFile;
        return f;
    }
    if (f.token == "basic-ascii") {
        f.kind = Kind::Listing;
        if (code) {
            f.refusal = "This is a BASIC listing, not machine code.";
            return f;
        }
        if (!basic.device) {
            f.refusal = noDialect(basic) + ": type the program in.";
            return f;
        }
        if (const std::string a = unknownAbbreviation(bytes, basic.unknownAbbreviations); !a.empty()) {
            f.refusal = "The listing uses " + a + ", which the " + machine +
                        " reads as a keyword that cannot be tokenized yet.";
            return f;
        }
        sharpdx::Tokenized t = sharpdx::tokenize(*basic.device, bytes);
        if (!t.ok) {
            f.refusal = "The listing does not tokenize: " + t.error + ".";
            return f;
        }
        if (const std::string k = unknownKeyword(t.bytes, basic.unknownKeywords); !k.empty()) {
            f.refusal = "The listing uses " + k + ", a keyword of the " + machine + " that cannot be tokenized yet.";
            return f;
        }
        f.payload = std::move(t.bytes);
        return f;
    }
    if (f.token == "basic-pc1403" || f.token == "basic-pc1360" || f.token == "ml-sc61860") {
        f.kind = f.token == "ml-sc61860" ? Kind::Code : Kind::TapeBasic;
        const std::string what = f.kind == Kind::Code ? "file" : "tape image";
        if ((fi.problems & SDE_PROBLEM_FATAL) != 0) {
            f.refusal = "The " + what + " is damaged: " + lastError("a checksum or the length does not match") + ".";
            f.damaged = true;
            return f;
        }
        if (code != (f.kind == Kind::Code)) {
            f.refusal = code ? "This is a BASIC program, not machine code."
                             : "This is machine code, not a BASIC program.";
            return f;
        }
        if (f.kind == Kind::TapeBasic && !basic.device) {
            f.refusal = noDialect(basic) + ", tape images too: CLOAD it from the cassette recorder.";
            return f;
        }
        // A BASIC tape names its computer's tokens: the PC-1360's (ID 72,
        // 73) or the PC-1403's, which the PC-1401 reads too.
        const bool pc1360Tape = f.token == "basic-pc1360";
        if (f.kind == Kind::TapeBasic && pc1360Tape != (basic.device == SDE_DEVICE_PC1360)) {
            f.refusal = std::string("The tape image holds a ") + (pc1360Tape ? "PC-1360" : "PC-1403") +
                        " program, not one for the " + machine + ".";
            return f;
        }
        std::uint8_t* out = nullptr;
        std::size_t len = 0;
        if (sde_payload(bytes.data(), bytes.size(), &out, &len) != SDE_OK) {
            f.refusal = "The " + what + " is damaged: " + lastError("its payload cannot be read") + ".";
            f.damaged = true;
            return f;
        }
        f.payload = sharpdx::take(out, len);
        f.name = fi.name;
        if (f.kind == Kind::Code) {
            f.loadAddress = static_cast<std::uint16_t>(fi.load_addr);
            if (fi.autorun) f.entry = static_cast<std::uint16_t>(fi.run_addr);
        } else {
            // Only the tape knows a password; a disk file has none.
            SdeTapeImage t{};
            if (sde_tape_image_info(bytes.data(), bytes.size(), &t) == SDE_OK) {
                f.hasPassword = t.tape_id == 0x71 || t.tape_id == 0x73;
                f.password = std::string(t.password, strnlen(t.password, sizeof t.password));
            }
            auto lines = programLines(f.payload);
            if (lines && !sharpdx::detokenize(*basic.device, *lines).ok) {
                f.refusal = "The tape image holds a program for another machine than the " + machine + ".";
                return f;
            }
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
        // Not all that its header promises: nothing tells its bytes from code.
        if ((fi.problems & SDE_PROBLEM_FATAL) != 0) {
            f.refusal = "The file is damaged: it ends before the length its header gives.";
            f.damaged = true;
            return f;
        }
        if (code) {
            f.payload = bytes;
            return f;
        }
        auto lines = programLines(bytes);
        if (!lines || (basic.device && !sharpdx::detokenize(*basic.device, *lines).ok)) {
            f.refusal = "This is neither a BASIC listing, a tape image nor " + machine + " program lines.";
            return f;
        }
        f.payload = std::move(*lines);
        return f;
    }
    f.kind = Kind::Other;
    f.refusal = sharpdx::holdsRefusal(f.token, wanted, machine);
    return f;
}

std::vector<std::uint8_t> tapeImage(const std::string& listingText, const std::string& name, std::string* error,
                                    const BasicDialect& basic) {
    if (!basic.device) {
        if (error) *error = noDialect(basic) + ".";
        return {};
    }
    sharpdx::Tokenized t = sharpdx::tokenize(*basic.device, sharpdx::Bytes(listingText.begin(), listingText.end()), name);
    if (!t.ok && error) *error = t.error;
    return std::move(t.bytes);
}

}  // namespace c1403::program
