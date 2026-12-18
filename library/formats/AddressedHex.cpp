#include "formats/AddressedHex.hpp"

#include "formats/Yaml.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace calcu::formats {

namespace {

std::string hex(std::uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof(b), "%X", v);
    return std::string(b);
}

} // namespace

int hexBytePair(const std::string& pair) {
    if (pair.size() != 2 || !std::isxdigit(static_cast<unsigned char>(pair[0])) ||
        !std::isxdigit(static_cast<unsigned char>(pair[1])))
        return -1;
    return static_cast<int>(std::strtol(pair.c_str(), nullptr, 16));
}

// Encodes `bytes` (a whole bank) using the `addressed-hex` dialect
// (docs/formats/README.md §1.1): 16-byte rows, or
// "$XXXX: XX..." for a run of consecutive whole rows that all share one
// uniform byte value -- exact, not a guess, since the run's end is always
// the next line's address (or the end of the bank, for the last line).
// Never collapses a partial trailing row, so the output stays parseable
// by parseAddressedHex (which requires lines
// to partition the block with no gap/overlap).
std::vector<std::string> formatAddressedHexLines(std::span<const std::uint8_t> bytes) {
    std::vector<std::string> lines;
    const size_t n = bytes.size();
    size_t i = 0;
    while (i < n) {
        const size_t rowEnd = std::min(i + 16, n);
        const std::uint8_t first = bytes[i];
        bool uniform = true;
        for (size_t k = i; k < rowEnd; ++k) {
            if (bytes[k] != first) { uniform = false; break; }
        }
        if (!uniform) {
            // Hand-rolled hex (not snprintf per byte): a whole floppy side is
            // 4096 rows, rewritten on every autosave.
            static const char kHex[] = "0123456789ABCDEF";
            char line[16];
            std::snprintf(line, sizeof(line), "$%04X: ", static_cast<unsigned>(i));
            std::string text(line);
            text.reserve(text.size() + 3 * 16 + 1);
            for (size_t k = i; k < rowEnd; ++k) {
                if (k != i) text += (k - i == 8) ? "  " : " ";
                text += kHex[bytes[k] >> 4];
                text += kHex[bytes[k] & 0x0F];
            }
            lines.push_back(std::move(text));
            i = rowEnd;
            continue;
        }
        size_t runEnd = rowEnd;
        while (runEnd + 16 <= n) {
            bool nextUniform = true;
            for (size_t k = runEnd; k < runEnd + 16; ++k) {
                if (bytes[k] != first) { nextUniform = false; break; }
            }
            if (!nextUniform) break;
            runEnd += 16;
        }
        char line[24];
        std::snprintf(line, sizeof(line), "$%04X: %02X...", static_cast<unsigned>(i), first);
        lines.push_back(line);
        i = runEnd;
    }
    return lines;
}

// This project's own dialect for a labeled, unambiguously-compactable hex
// dump: lines of "$XXXX: <up to 16 space-separated hex byte pairs>" or
// "$XXXX: XX..." where the trailing "..." means "byte XX repeats from this
// address up to (but not including) the next line's address, or the end of
// `blockLength` for the last line." Lines must partition [0, blockLength)
// exactly -- no gap, no overlap -- which is what makes "..." exact rather
// than a guess (unlike the elided `debugDumpMemRegion` console dump this
// mirrors). Designed to be the direct output of a "dump whole card, ready
// to paste" debug feature, so a real memory dump needs no reformatting to
// become a `bytes: |` block.
bool parseAddressedHex(const std::string& text, std::uint32_t blockLength,
                              std::vector<std::uint8_t>* out, std::string* error) {
    struct Line {
        std::uint32_t addr = 0;
        bool isRun = false;
        std::uint8_t runByte = 0;
        std::vector<std::uint8_t> bytes;
    };
    std::vector<Line> lines;

    size_t pos = 0;
    while (pos <= text.size()) {
        size_t nl = text.find('\n', pos);
        std::string raw = (nl == std::string::npos) ? text.substr(pos) : text.substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? text.size() + 1 : nl + 1;

        size_t b = raw.find_first_not_of(" \t\r");
        if (b == std::string::npos) continue;  // blank line
        size_t e = raw.find_last_not_of(" \t\r");
        std::string s = raw.substr(b, e - b + 1);

        if (s[0] != '$') { *error = "addressed-hex line must start with '$': '" + s + "'"; return false; }
        size_t colon = s.find(':');
        if (colon == std::string::npos) {
            *error = "addressed-hex line missing ':': '" + s + "'";
            return false;
        }
        char* endp = nullptr;
        std::string addrStr = s.substr(1, colon - 1);
        long addrVal = std::strtol(addrStr.c_str(), &endp, 16);
        if (addrStr.empty() || !endp || *endp != '\0' || addrVal < 0) {
            *error = "bad address in addressed-hex line: '" + s + "'";
            return false;
        }

        std::vector<std::string> toks;
        {
            std::string tok;
            for (size_t i = colon + 1; i <= s.size(); ++i) {
                char c = (i < s.size()) ? s[i] : ' ';
                if (std::isspace(static_cast<unsigned char>(c))) {
                    if (!tok.empty()) { toks.push_back(tok); tok.clear(); }
                } else {
                    tok.push_back(c);
                }
            }
        }
        if (toks.empty()) { *error = "empty addressed-hex line: '" + s + "'"; return false; }

        Line line;
        line.addr = static_cast<std::uint32_t>(addrVal);
        if (toks.size() == 1 && toks[0].size() == 5 && toks[0].substr(2) == "...") {
            int v = hexBytePair(toks[0].substr(0, 2));
            if (v < 0) { *error = "bad run byte in addressed-hex line: '" + s + "'"; return false; }
            line.isRun = true;
            line.runByte = static_cast<std::uint8_t>(v);
        } else {
            line.isRun = false;
            for (const auto& tok : toks) {
                int v = hexBytePair(tok);
                if (v < 0) {
                    *error = "'" + tok + "' is not a hex byte pair in addressed-hex line: '" + s + "'";
                    return false;
                }
                line.bytes.push_back(static_cast<std::uint8_t>(v));
            }
        }
        lines.push_back(std::move(line));
    }
    if (lines.empty()) { *error = "addressed-hex block has no lines"; return false; }
    std::sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) { return a.addr < b.addr; });

    out->assign(blockLength, 0);
    std::uint32_t cursor = 0;
    for (size_t i = 0; i < lines.size(); ++i) {
        const Line& line = lines[i];
        if (line.addr != cursor) {
            *error = "addressed-hex lines have a gap or overlap at/near $" + hex(cursor);
            return false;
        }
        if (line.isRun) {
            std::uint32_t end = (i + 1 < lines.size()) ? lines[i + 1].addr : blockLength;
            if (end <= cursor || end > blockLength) {
                *error = "addressed-hex run at $" + hex(cursor) + " has an invalid length";
                return false;
            }
            std::fill(out->begin() + cursor, out->begin() + end, line.runByte);
            cursor = end;
        } else {
            std::uint32_t end = cursor + static_cast<std::uint32_t>(line.bytes.size());
            if (end > blockLength) {
                *error = "addressed-hex line at $" + hex(cursor) + " overruns the block";
                return false;
            }
            std::copy(line.bytes.begin(), line.bytes.end(), out->begin() + cursor);
            cursor = end;
        }
    }
    if (cursor != blockLength) {
        *error = "addressed-hex block covers 0x" + hex(cursor) + " bytes but needs 0x" +
                 hex(blockLength);
        return false;
    }
    return true;
}

std::string addressedHexBlock(std::span<const std::uint8_t> bytes, int indent) {
    const std::string in(static_cast<std::size_t>(indent), ' ');
    std::string out = in + "encoding: addressed-hex\n" + in + "bytes: |\n";
    for (const std::string& line : formatAddressedHexLines(bytes)) {
        out += in;
        out += "  ";
        out += line;
        out += '\n';
    }
    return out;
}

bool readAddressedHexBlock(const YamlNode& block, std::uint32_t blockLength, const std::string& where,
                           std::vector<std::uint8_t>* out, std::string* error) {
    if (!block.requireOnlyKeys({"encoding", "bytes"}, error)) return false;
    std::string encoding, text;
    const YamlNode* encodingNode = block.find("encoding");
    const YamlNode* bytes = block.find("bytes");
    if (!encodingNode || !encodingNode->asString(&encoding, error) || encoding != "addressed-hex") {
        *error = where + "expected 'encoding: addressed-hex'";
        return false;
    }
    if (!bytes || !bytes->asString(&text, error)) {
        *error = where + "missing 'bytes'";
        return false;
    }
    if (!parseAddressedHex(text, blockLength, out, error)) {
        *error = where + *error;
        return false;
    }
    return true;
}

} // namespace calcu::formats
