#include "debugger/Listing.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>

#include "debugger/CuasmListing.hpp"
#include "files/Files.hpp"

namespace calcu::debugger {

namespace fs = std::filesystem;

namespace {

// The four hex digits that start a `.SYMBOLS:` line.
bool hexField(const std::string& t, uint32_t* value) {
    uint32_t v = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        const char c = i < t.size() ? t[i] : '\0';
        int d = -1;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        if (d < 0) return false;
        v = v * 16 + uint32_t(d);
    }
    *value = v;
    return true;
}

} // namespace

SourceReader diskReader() {
    return [](const std::string& path, std::vector<std::string>* lines) {
        std::ifstream in(files::toPath(path), std::ios::binary);
        if (!in) return false;
        lines->clear();
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            lines->push_back(line);
        }
        return true;
    };
}

std::string absolutePath(const std::string& path, const std::string& baseDir) {
    fs::path p = files::toPath(path);
    if (p.is_relative()) p = (baseDir.empty() ? fs::current_path() : files::toPath(baseDir)) / p;
    return files::fromPathNative(p.lexically_normal());
}

std::string directoryOf(const std::string& path) {
    return files::fromPathNative(files::toPath(path).parent_path());
}

std::string normalizeSourceText(const std::string& text) {
    std::string out;
    bool space = false;
    for (char c : text) {
        if (std::isspace(static_cast<unsigned char>(c))) { space = !out.empty(); continue; }
        if (space) { out += ' '; space = false; }
        out += c;
    }
    return out;
}

// ── Loading ───────────────────────────────────────────────────────────────

bool loadListing(const std::string& path, Listing* out, std::string* error, SourceReader reader) {
    const std::string abs = absolutePath(path);
    std::vector<std::string> text;
    if (!reader(abs, &text)) {
        if (error) *error = "can't read listing " + abs;
        return false;
    }
    if (!detectCuasm(text)) {
        if (error) *error = "unrecognised listing format: " + abs;
        return false;
    }
    *out = Listing();
    return parseCuasm(abs, text, out, error);
}

bool loadSymbolFile(const std::string& path, Listing* out, std::string* error, SourceReader reader) {
    std::vector<std::string> text;
    const std::string abs = absolutePath(path);
    if (!reader(abs, &text)) {
        if (error) *error = "can't read symbol file " + abs;
        return false;
    }
    *out = Listing();
    out->format = "symbols";
    bool inTable = false;
    for (const std::string& raw : text) {
        const std::string t = normalizeSourceText(raw);
        if (t.empty() || t[0] == ';') continue;
        if (t == ".SYMBOLS:" || t == ".symbols:") { inTable = true; continue; }
        if (!inTable) continue;
        const size_t sp = t.find(' ');
        if (sp != 4) continue;
        uint32_t v = 0;
        if (!hexField(t, &v)) continue;
        std::string name = t.substr(5);
        const size_t end = name.find_first_of(" ;");
        if (end != std::string::npos) name.resize(end);
        if (!name.empty()) out->symbols[name] = uint16_t(v);
    }
    if (out->symbols.empty()) {
        if (error) *error = "no .SYMBOLS: entries in " + abs;
        return false;
    }
    return true;
}

bool loadListingWithSymbols(const std::string& listingPath, const std::vector<std::string>& symbolFiles, Listing* out,
                            std::vector<std::string>* warnings, SourceReader reader) {
    std::string err;
    *out = Listing();
    bool loaded = false;
    if (!listingPath.empty()) {
        if (!loadListing(listingPath, out, &err, reader)) {
            warnings->push_back("listing not loaded: " + err);
            return false;
        }
        for (const std::string& w : out->warnings) warnings->push_back(listingPath + ": " + w);
        loaded = true;
    } else {
        out->format = "symbols";
    }
    for (const std::string& path : symbolFiles) {
        Listing symbols;
        if (loadSymbolFile(path, &symbols, &err, reader)) {
            out->symbols.insert(symbols.symbols.begin(), symbols.symbols.end());
            loaded = true;
        } else {
            warnings->push_back(err);
        }
    }
    return loaded;
}

} // namespace calcu::debugger
