#include "sharpdx/SharpDx.hpp"

namespace sharpdx {

Bytes take(std::uint8_t* out, std::size_t len) {
    Bytes v(out, out + len);
    sde_buf_free(out, len);
    return v;
}

std::string lastError(std::string_view fallback) {
    const char* e = sde_last_error();
    return e && *e ? std::string(e) : std::string(fallback);
}

std::optional<SdeFileInfo> fileInfo(const Bytes& bytes) {
    SdeFileInfo fi{};
    if (sde_file_info(bytes.data(), bytes.size(), &fi) != SDE_OK || fi.kind == nullptr) return std::nullopt;
    return fi;
}

Tokenized tokenize(SdeDevice device, const Bytes& listing, const std::optional<std::string>& tapeName) {
    Tokenized t;
    std::uint8_t* out = nullptr;
    std::size_t len = 0;
    // SDE_SEGMENT_MARKER_MEMORY: a `#SEGMENT` line (two programs, each
    // numbered on its own, one after the other) becomes the bare FF the ROM
    // stores in the program area, not the FF 00 00 a serial SAVE sends.
    if (sde_tokenize(device, tapeName ? 1 : 0, SDE_SEGMENT_MARKER_MEMORY, tapeName ? tapeName->c_str() : nullptr,
                     listing.data(), listing.size(), &out, &len) != SDE_OK) {
        t.error = lastError("libsharpdx gave no reason");
        return t;
    }
    t.bytes = take(out, len);
    t.ok = true;
    return t;
}

Lines detokenize(SdeDevice device, const Bytes& records) {
    Lines l;
    std::uint8_t* out = nullptr;
    std::size_t len = 0;
    if (sde_detokenize(device, records.data(), records.size(), SDE_LINE_ENDING_LF, &out, &len) != SDE_OK) {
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

std::string words(std::string_view token) {
    if (token == "text") return "plain text";
    if (token.starts_with("wav")) return "a cassette recording";
    if (token == "basic-pc1500" || token == "ml-lh5801") return "a PC-1500 file (CE-158 header)";
    if (token == "basic-pc1600" || token == "ml-z80") return "a PC-1600 file";
    if (token == "basic-pc1403" || token == "ml-sc61860") return "a PC-1403 tape image";
    if (token == "data-pc1403") return "PC-1403 PRINT# data";
    if (token == "reserve") return "a Reserve Area (CE-158 header)";
    if (token == "reserve-text") return "a Reserve Area as text";
    if (token == "variables") return "variables (CE-158 header)";
    if (token == "variables-text") return "variables as text";
    return std::string(token);
}

std::string holdsRefusal(std::string_view token, Wanted wanted, std::string_view machine) {
    const std::string who = machine.empty() ? std::string() : std::string(machine) + " ";
    return "This file holds " + words(token) +
           (wanted == Wanted::Code ? ", not " + who + "machine code." : ", not a " + who + "BASIC program.");
}

}  // namespace sharpdx
