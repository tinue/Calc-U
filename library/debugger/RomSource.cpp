#include "debugger/RomSource.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>

namespace calcu::debugger {

namespace fs = std::filesystem;

namespace {

// The header names the dump within its first lines.
constexpr std::size_t kHeaderLines = 16;

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trimmed(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) a++;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) b--;
    return s.substr(a, b - a);
}

bool identStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == '$'; }
bool identChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.' || c == '$' || c == '?' || c == '@';
}

// The directives that lay down data rather than code, in the three
// assemblers' spellings.
bool dataDirective(const std::string& instruction) {
    static const char* const kData[] = {"db",     "dw",     "dm",     "ds",     "defb",  "defw",  "defm",   "defs",
                                        ".db",    ".dw",    ".ds",    ".byte",  ".word", ".ascii", ".asciz", ".fcb",
                                        ".fdb",   ".fcc",   ".str",   ".strz",  ".blkb", ".rmb",   ".blkw",  ".text"};
    std::size_t end = 0;
    while (end < instruction.size() && !std::isspace(static_cast<unsigned char>(instruction[end]))) end++;
    const std::string first = lower(instruction.substr(0, end));
    for (const char* d : kData)
        if (first == d) return true;
    return false;
}

// `NAME = value`, `NAME EQU value`, `NAME: equ value`: a name, not code.
bool equate(const std::string& instruction) {
    const std::string t = lower(instruction);
    return t.find(" equ ") != std::string::npos || t.rfind("equ ", 0) == 0 || t.rfind(".equ", 0) == 0 ||
           t.find(" = ") != std::string::npos || t.rfind("= ", 0) == 0 || t.find(" .equ ") != std::string::npos;
}

struct AddressComment {
    std::size_t at = 0;            // where the `;` stands
    std::uint16_t addr = 0;
    std::vector<std::uint8_t> bytes;   // empty: no hex bytes (a data line's text)
};

// The first `; AAAA  ` of the line, with the hex bytes after it where they are.
std::optional<AddressComment> addressComment(const std::string& line) {
    for (std::size_t semi = line.find(';'); semi != std::string::npos; semi = line.find(';', semi + 1)) {
        std::size_t p = semi + 1;
        while (p < line.size() && line[p] == ' ') p++;
        if (p == semi + 1 || p + 4 > line.size()) continue;
        std::uint32_t addr = 0;
        bool hex = true;
        for (std::size_t i = 0; i < 4; i++) {
            const int d = hexDigit(line[p + i]);
            if (d < 0) hex = false;
            addr = addr * 16 + std::uint32_t(d < 0 ? 0 : d);
        }
        if (!hex) continue;
        p += 4;
        // Two spaces part the address from the bytes (or a data line's text).
        if (p + 2 > line.size() || line[p] != ' ' || line[p + 1] != ' ') continue;
        p += 2;
        AddressComment c;
        c.at = semi;
        c.addr = static_cast<std::uint16_t>(addr);
        std::size_t end = p;
        while (end < line.size() && hexDigit(line[end]) >= 0) end++;
        const bool ends = end == line.size() || std::isspace(static_cast<unsigned char>(line[end]));
        if (end > p && (end - p) % 2 == 0 && ends)
            for (std::size_t i = p; i < end; i += 2) c.bytes.push_back(std::uint8_t(hexDigit(line[i]) * 16 + hexDigit(line[i + 1])));
        return c;
    }
    return std::nullopt;
}

// The label a line starts with (`NAME:` at the line's start); the rest of
// the line after it in `rest`.
std::string labelOf(const std::string& line, std::string* rest) {
    *rest = line;
    if (line.empty() || !identStart(line[0])) return {};
    std::size_t end = 1;
    while (end < line.size() && identChar(line[end])) end++;
    if (end >= line.size() || line[end] != ':') return {};
    *rest = line.substr(end + 1);
    // `NAME: equ 10H` names a value, not a place in the code.
    if (equate(" " + trimmed(*rest) + " ")) return {};
    return line.substr(0, end);
}

} // namespace

std::string romSourceMd5(const std::vector<std::string>& text) {
    for (std::size_t i = 0; i < text.size() && i < kHeaderLines; i++) {
        const std::string& line = text[i];
        const std::size_t at = lower(line).find("md5");
        if (at == std::string::npos) continue;
        std::size_t p = at + 3;
        while (p < line.size() && (line[p] == ' ' || line[p] == ':' || line[p] == '=')) p++;
        std::size_t end = p;
        while (end < line.size() && hexDigit(line[end]) >= 0) end++;
        if (end - p == 32) return lower(line.substr(p, 32));
    }
    return {};
}

std::string romSourceMd5Of(const std::string& path) {
    std::ifstream in(fs::path(path), std::ios::binary);
    if (!in) return {};
    std::vector<std::string> head;
    std::string line;
    while (head.size() < kHeaderLines && std::getline(in, line)) head.push_back(line);
    return romSourceMd5(head);
}

void parseRomSource(const std::string& path, const std::vector<std::string>& text, Listing* out) {
    *out = Listing();
    out->format = "rom-source";
    out->files.push_back(path);
    std::vector<std::string> pending;   // labels waiting for the next address
    for (std::size_t i = 0; i < text.size(); i++) {
        std::string line = text[i];
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string rest;
        const std::string label = labelOf(line, &rest);
        if (!label.empty()) pending.push_back(label);
        const std::optional<AddressComment> c = addressComment(rest);
        if (!c) continue;
        const std::string instruction = trimmed(rest.substr(0, c->at));
        if (instruction.empty() || equate(" " + instruction + " ")) continue;
        for (const std::string& name : pending) out->symbols.emplace(name, c->addr);
        pending.clear();
        if (dataDirective(instruction) || c->bytes.empty()) continue;
        ListingLine l;
        l.addr = c->addr;
        l.bytes = c->bytes;
        l.file = 0;
        l.line = static_cast<int>(i + 1);
        out->lines.push_back(std::move(l));
    }
}

bool readRomSource(const std::string& path, Listing* out, std::string* error, SourceReader reader) {
    const std::string abs = absolutePath(path);
    std::vector<std::string> text;
    if (!reader(abs, &text)) {
        if (error) *error = "can't read " + abs;
        return false;
    }
    parseRomSource(abs, text, out);
    if (out->lines.empty()) {
        if (error) *error = abs + " has no line of the form `<code>  ; AAAA  <hex bytes>`";
        return false;
    }
    return true;
}

std::vector<std::string> findRomSources(const std::vector<std::string>& folders, std::vector<std::string>* problems) {
    std::vector<std::string> found;
    for (const std::string& folder : folders) {
        std::error_code ec;
        const fs::path root(folder);
        if (!fs::is_directory(root, ec)) {
            if (problems) problems->push_back(folder + ": not a folder");
            continue;
        }
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        if (ec) {
            if (problems) problems->push_back(folder + ": " + ec.message());
            continue;
        }
        for (; it != end; it.increment(ec)) {
            if (ec) {
                if (problems) problems->push_back(folder + ": " + ec.message());
                break;
            }
            std::error_code fe;
            if (!it->is_regular_file(fe)) continue;
            if (lower(it->path().extension().string()) != ".asm") continue;
            found.push_back(absolutePath(it->path().string()));
        }
    }
    std::sort(found.begin(), found.end());
    found.erase(std::unique(found.begin(), found.end()), found.end());
    return found;
}

} // namespace calcu::debugger
