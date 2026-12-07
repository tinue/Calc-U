#include "Sc61Listing.hpp"

#include <cctype>
#include <cstdint>
#include <regex>
#include <string_view>

#include "debugger/CuasmListing.hpp"
#include "debugger/ListingSymbolReaders.hpp"

namespace c1403 {

using calcu::debugger::Listing;
using calcu::debugger::ListingInput;
using calcu::debugger::ListingLine;

namespace {

constexpr std::string_view kAssembler = "SC61860 ASSEMBLER";
constexpr std::string_view kAssemblyList = "ASSEMBLY LIST OF [";
constexpr std::string_view kMapList = "MAP LIST OF [";
// The bytes of a line start in this column, after "NNNNN:AAAA  ".
constexpr std::size_t kBytesColumn = 12;

bool isHex(char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

// The hex pairs from `from` up to the first character that is not a hex digit.
std::vector<std::uint8_t> bytesAt(const std::string& line, std::size_t from) {
    std::vector<std::uint8_t> out;
    std::size_t i = from;
    while (i + 1 < line.size() && isHex(line[i]) && isHex(line[i + 1])) {
        out.push_back(static_cast<std::uint8_t>(std::stoi(line.substr(i, 2), nullptr, 16)));
        i += 2;
    }
    return out;
}

// The name in "… LIST OF [name]".
std::string bracketed(const std::string& line, std::string_view after) {
    const std::size_t at = line.find(after);
    if (at == std::string::npos) return {};
    const std::size_t from = at + after.size();
    const std::size_t to = line.find(']', from);
    return to == std::string::npos ? std::string() : line.substr(from, to - from);
}

} // namespace

bool detectSc61(const std::vector<std::string>& text) {
    for (std::size_t i = 0; i < text.size() && i < 5; ++i)
        if (text[i].find(kAssembler) != std::string::npos && text[i].find(kAssemblyList) != std::string::npos) return true;
    return false;
}

bool parseSc61(const ListingInput& in, Listing* out, std::string* error) {
    static const std::regex kLine(R"(^(\d{5}):([0-9A-Fa-f]{4}))");
    static const std::regex kSymbol(R"((\S+)\s*:\s*([0-9A-Fa-f]+)h(?=\s|$))");
    out->format = "sc61";
    std::string main = in.source;
    bool map = false;
    bool lastWasCode = false;
    for (std::string line : in.text) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find(kAssembler) != std::string::npos) {
            if (line.find(kMapList) != std::string::npos) {
                map = true;
            } else if (const std::string name = bracketed(line, kAssemblyList); main.empty() && !name.empty()) {
                main = calcu::debugger::absolutePath(name, calcu::debugger::directoryOf(in.path));
            }
            lastWasCode = false;
            continue;
        }
        if (map) {
            for (std::sregex_iterator it(line.begin(), line.end(), kSymbol), end; it != end; ++it)
                out->symbols[(*it)[1].str()] = static_cast<std::uint16_t>(std::stoul((*it)[2].str(), nullptr, 16));
            continue;
        }
        std::smatch m;
        if (std::regex_search(line, m, kLine)) {
            lastWasCode = false;
            if (line.size() <= kBytesColumn || line[10] != ' ' || line[11] != ' ') continue;
            std::vector<std::uint8_t> bytes = bytesAt(line, kBytesColumn);
            if (bytes.empty()) continue;   // a label, a comment, ORG, EQU
            ListingLine l;
            l.addr = static_cast<std::uint16_t>(std::stoul(m[2].str(), nullptr, 16));
            l.bytes = std::move(bytes);
            l.file = 0;
            l.line = std::stoi(m[1].str());
            out->lines.push_back(std::move(l));
            lastWasCode = true;
            continue;
        }
        // More bytes of the line above (DB and DW of more than four bytes):
        // twelve spaces, then the bytes.
        if (lastWasCode && line.size() > kBytesColumn && line.find_first_not_of(' ') == kBytesColumn) {
            const std::vector<std::uint8_t> more = bytesAt(line, kBytesColumn);
            if (!more.empty()) {
                std::vector<std::uint8_t>& bytes = out->lines.back().bytes;
                bytes.insert(bytes.end(), more.begin(), more.end());
                continue;
            }
        }
        lastWasCode = false;
    }
    if (main.empty()) main = in.path.substr(0, in.path.find_last_of('.')) + ".asm";
    out->files = {calcu::debugger::absolutePath(main)};
    if (out->lines.empty() && out->symbols.empty()) {
        if (error) *error = "no code or symbols in " + in.path;
        return false;
    }
    return true;
}

const calcu::debugger::ListingFormats& listingFormats1403() {
    static const calcu::debugger::ListingFormats kFormats = {calcu::debugger::kCuasmListing,
                                                             {"sc61", detectSc61, parseSc61}};
    return kFormats;
}

std::vector<const calcu::debugger::SymbolReader*> symbolReaders1403() {
    static const calcu::debugger::ListingSymbolReaders kReaders(listingFormats1403());
    return kReaders.readers();
}

} // namespace c1403
