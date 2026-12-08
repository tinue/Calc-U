#include "debugger/RomSource.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>

#include "debugger/CuasmListing.hpp"
#include "debugger/TextFields.hpp"
#include "files/Files.hpp"
#include "formats/Md5.hpp"
#include "machine/Names.hpp"
#include "sessions/Json.hpp"

namespace calcu::debugger {

namespace fs = std::filesystem;

namespace {

// The header names the dump within its first lines.
constexpr std::size_t kHeaderLines = 16;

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
    const std::string first = calcu::machine::lowerAscii(instruction.substr(0, end));
    for (const char* d : kData)
        if (first == d) return true;
    return false;
}

// `NAME = value`, `NAME EQU value`, `NAME: equ value`: a name, not code.
bool equate(const std::string& instruction) {
    const std::string t = calcu::machine::lowerAscii(instruction);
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
        const std::size_t at = calcu::machine::lowerAscii(line).find("md5");
        if (at == std::string::npos) continue;
        std::size_t p = at + 3;
        while (p < line.size() && (line[p] == ' ' || line[p] == ':' || line[p] == '=')) p++;
        std::size_t end = p;
        while (end < line.size() && hexDigit(line[end]) >= 0) end++;
        if (end - p == 32) return calcu::machine::lowerAscii(line.substr(p, 32));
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

std::string romSourceDebugInfoPath(const std::string& path) {
    fs::path p = calcu::files::toPath(path);
    p.replace_extension(".dbg.json");
    return calcu::files::fromPath(p);
}

bool readRomSourceDebugInfo(const std::string& path, const RomImage& image, Listing* out, std::string* why,
                            SourceReader reader) {
    namespace sessions = calcu::sessions;
    auto fail = [why](const std::string& text) {
        if (why) *why = text;
        return false;
    };
    const std::string asmPath = absolutePath(path);
    const std::string dbgPath = romSourceDebugInfoPath(asmPath);
    std::vector<std::string> text;
    if (!reader(dbgPath, &text)) return fail("can't read it");
    std::string whole;
    for (const std::string& line : text) whole += line + '\n';
    const std::optional<sessions::Value> doc = sessions::parseJson(whole);
    if (!doc || !sessions::isObject(&*doc)) return fail("not JSON");
    if (sessions::textOf(*doc, "format") != "calcu-asm-debug" || sessions::intOf(*doc, "version") != 1)
        return fail("not calcu-asm-debug version 1");
    const std::string dir = directoryOf(dbgPath);
    const sessions::Value* sources = sessions::member(*doc, "sources");
    if (!sources || !sources->elements() || sources->elements()->empty()) return fail("no sources");
    const sessions::Value& first = sources->elements()->front();
    if (absolutePath(sessions::textOf(first, "path"), dir) != asmPath)
        return fail("its first source is " + sessions::textOf(first, "path") + ", not this file");
    std::string problem;
    const std::optional<std::vector<std::uint8_t>> source = calcu::files::readBytes(calcu::files::toPath(asmPath), &problem);
    if (!source) return fail("can't read the source: " + problem);
    if (calcu::machine::lowerAscii(sessions::textOf(first, "md5")) != calcu::formats::md5Hex(*source))
        return fail("the source changed since it was written (MD5)");
    const sessions::Value* outputs = sessions::member(*doc, "outputs");
    if (!outputs || !outputs->elements() || outputs->elements()->size() != 1) return fail("not one output");
    const sessions::Value& output = outputs->elements()->front();
    if (!image.data || std::int64_t(image.size) != sessions::intOf(output, "size", -1) ||
        calcu::machine::lowerAscii(sessions::textOf(output, "md5")) != calcu::formats::md5Hex(image.data, image.size))
        return fail("its output is not this ROM image (MD5)");
    CuasmProgram program;
    std::string error;
    if (!readCuasmRecord(*doc, dir, {std::vector<std::uint8_t>(image.data, image.data + image.size)}, &program, &error))
        return fail(error);
    *out = std::move(program.listing);
    // The labels name places in the ROM; the constants (RAM, ports) are
    // left out, as the comments' equates are.
    out->symbols.clear();
    for (const CuasmProgram::Label& label : program.labels) out->symbols.emplace(label.name, label.value);
    if (out->lines.empty()) return fail("no line");
    return true;
}

bool readRomSource(const std::string& path, Listing* out, std::string* error, const RomImage& image, std::string* note,
                   SourceReader reader) {
    const std::string abs = absolutePath(path);
    if (image.data) {
        const std::string dbgPath = romSourceDebugInfoPath(abs);
        std::error_code ec;
        if (fs::exists(calcu::files::toPath(dbgPath), ec)) {
            std::string why;
            if (readRomSourceDebugInfo(abs, image, out, &why, reader)) return true;
            if (note) *note = dbgPath + " is not used (" + why + "); the lines come from the comments";
        }
    }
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
            if (calcu::machine::lowerAscii(it->path().extension().string()) != ".asm") continue;
            found.push_back(absolutePath(it->path().string()));
        }
    }
    std::sort(found.begin(), found.end());
    found.erase(std::unique(found.begin(), found.end()), found.end());
    return found;
}

} // namespace calcu::debugger
