// The SC61860 decoder (core/Debug/Sc61860Decoder) against listings of the
// SC61 cross assembler: tests/fixtures/sc61/opcodes.asm, every opcode the
// SC61 takes with its operands, assembled once into opcodes.lst and
// opcodes.bin; each instruction's bytes decode to the listing's text, its
// labels as the names. Where PC-1403-ROM-Dev is at hand ($PC1403_ROM_DEV,
// else ~/Development/sharp/PC-1403/PC-1403-ROM-Dev), the PC-1403 and
// PC-1401 ROM disassemblies too, by the operands' values (they name what the
// decoder writes as numbers).

#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "CPU/Sc61860.hpp"
#include "Debug/Sc61860Decoder.hpp"
#include "TestHarness.hpp"
#include "testing/Files.hpp"

using calcu::machine::Flow;
using c1403::decodeSc61860;
using c1403::Sc61860Fetch;

namespace {

const std::string kFixtures = "tests/fixtures/sc61/";

std::string trim(const std::string& s) {
    const auto b = s.find_first_not_of(" \t\r");
    if (b == std::string::npos) return {};
    return s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
}

// Runs of blanks as one space; an empty comment dropped.
std::string normalised(const std::string& s) {
    std::string out;
    for (char c : trim(s)) {
        if (c == '\t') c = ' ';
        if (c == ' ' && !out.empty() && out.back() == ' ') continue;
        out += c;
    }
    if (out.size() >= 2 && out.compare(out.size() - 2, 2, " ;") == 0) out.resize(out.size() - 2);
    return out;
}

std::vector<std::uint8_t> hexBytes(const std::string& s) {
    std::vector<std::uint8_t> out;
    for (std::size_t i = 0; i + 1 < s.size(); i += 2)
        out.push_back(static_cast<std::uint8_t>(std::stoul(s.substr(i, 2), nullptr, 16)));
    return out;
}

bool isHex(const std::string& s) {
    return !s.empty() && s.find_first_not_of("0123456789ABCDEF") == std::string::npos;
}

struct ListingLine {
    std::uint16_t address = 0;
    std::vector<std::uint8_t> bytes;
    std::string statement;   // normalised
};

// The SC61's listing: "NNNNN:AAAA  BYTES     CYCLES LABEL:       STATEMENT",
// fixed columns; the MAP LIST at its end gives each label's address.
struct Listing {
    std::vector<ListingLine> lines;
    std::map<std::uint64_t, std::string> names;
};

Listing readListing(const std::string& text) {
    Listing l;
    std::istringstream in(text);
    std::string line;
    bool map = false;
    while (std::getline(in, line)) {
        if (line.find("MAP LIST") != std::string::npos) map = true;
        if (map) {   // " NAME            :   E030h         NAME2 ..."
            std::istringstream words(line);
            std::string name, colon, address;
            while (words >> name >> colon >> address)
                if (colon == ":" && address.size() == 5 && address.back() == 'h')
                    l.names.emplace(std::stoul(address.substr(0, 4), nullptr, 16), name);
            continue;
        }
        if (line.size() < 42 || line[5] != ':' || !isHex(line.substr(6, 4))) continue;
        ListingLine ll;
        ll.address = static_cast<std::uint16_t>(std::stoul(line.substr(6, 4), nullptr, 16));
        ll.bytes = hexBytes(trim(line.substr(12, 10)));
        ll.statement = normalised(line.substr(42));
        l.lines.push_back(std::move(ll));
    }
    return l;
}

std::string word(const std::string& s) { return s.substr(0, s.find(' ')); }

} // namespace

TEST(decoder_reads_the_sc61_listing_back) {
    const Listing l = readListing(calcu::testing::readText(kFixtures + "opcodes.lst"));
    const std::vector<std::uint8_t> image = calcu::testing::readBytes(kFixtures + "opcodes.bin");
    CHECK(!image.empty());
    CHECK_EQ(l.names.size(), std::size_t{6});
    constexpr std::uint16_t kBase = 0xE030;
    const Sc61860Fetch fetch = [&](std::uint16_t a) -> std::optional<std::uint8_t> {
        if (a < kBase || a - kBase >= static_cast<int>(image.size())) return std::nullopt;
        return image[a - kBase];
    };
    const c1403::Sc61860Names names = [&](std::uint64_t a) {
        const auto n = l.names.find(a);
        return n == l.names.end() ? std::string() : n->second;
    };
    std::size_t decoded = 0;
    std::vector<bool> seen(256);
    for (const ListingLine& ll : l.lines) {
        const std::string m = word(ll.statement);
        if (ll.bytes.empty() || m == "DL" || m == "DW") continue;   // directives, CASE2's table
        // The image holds what the listing shows.
        for (std::size_t i = 0; i < ll.bytes.size(); ++i) CHECK_EQ(fetch(ll.address + i).value_or(0), ll.bytes[i]);
        const c1403::Sc61860Instruction ins = decodeSc61860(ll.address, fetch, names);
        if (ins.text != ll.statement)
            std::fprintf(stderr, "  %04X: decoded \"%s\", listed \"%s\"\n", ll.address, ins.text.c_str(),
                         ll.statement.c_str());
        CHECK_EQ(ins.text, ll.statement);
        // CASE2's cells take in its two entries and the default.
        CHECK_EQ(ins.cells, m == "CASE2" ? 1u + 3 * 2 + 2 : static_cast<std::uint32_t>(ll.bytes.size()));
        seen[ll.bytes[0]] = true;
        ++decoded;
    }
    CHECK(decoded > 150);
    // Every opcode but the LP and CAL ranges' inner ones is in the fixture.
    for (unsigned op = 0; op < 256; ++op)
        if ((op < 0x80 || op > 0xBF) && op < 0xE0) CHECK(seen[op]);
}

TEST(decoder_spells_numbers_and_targets) {
    auto text = [](std::vector<std::uint8_t> code, std::uint16_t at = 0xE030, c1403::Sc61860Names names = {}) {
        const Sc61860Fetch fetch = [&](std::uint16_t a) -> std::optional<std::uint8_t> {
            const std::uint16_t i = static_cast<std::uint16_t>(a - at);
            if (i >= code.size()) return std::nullopt;
            return code[i];
        };
        return decodeSc61860(at, fetch, names).text;
    };
    CHECK_EQ(text({0x02, 0x0A}), std::string("LIA $0A"));
    CHECK_EQ(text({0x10, 0x3C, 0x00}), std::string("LIDP $3C00"));
    CHECK_EQ(text({0x28, 0x10}), std::string("JRNZP $E041"));   // from the opcode's address + 1
    CHECK_EQ(text({0x2D, 0x02}), std::string("JRM $E02F"));
    CHECK_EQ(text({0xFD, 0x48}), std::string("CAL $1D48"));
    CHECK_EQ(text({0xA5}), std::string("LP $25"));
    CHECK_EQ(text({0x7A, 0x03, 0xE0, 0x50}), std::string("CASE1 $03,$E050"));
    CHECK_EQ(text({0x16}), std::string("DB $16"));
    CHECK_EQ(text({0x33}), std::string("DB $33 ; STH"));
    CHECK_EQ(text({0xD7, 0x80}), std::string("DB $D7,$80 ; CPID $80"));
    // A name for an address, a number where none is given.
    const c1403::Sc61860Names names = [](std::uint64_t a) { return a == 0x1D48 ? std::string("FARCALL_08") : ""; };
    CHECK_EQ(text({0x78, 0x1D, 0x48}, 0xE030, names), std::string("CALL FARCALL_08"));
    CHECK_EQ(text({0x78, 0x1D, 0x4A}, 0xE030, names), std::string("CALL $1D4A"));
    // Cells past those given read 0; CASE2 without its CASE1 is its opcode alone.
    CHECK_EQ(text({0x79}), std::string("JP $0000"));
    const Sc61860Fetch none = [](std::uint16_t a) -> std::optional<std::uint8_t> {
        return a == 0x9000 ? std::optional<std::uint8_t>(0x69) : std::nullopt;
    };
    CHECK_EQ(decodeSc61860(0x9000, none).cells, 1u);
}

TEST(decoder_flow_of_calls_and_returns) {
    CHECK_EQ(c1403::sc61860Flow(0x78), Flow::Call);   // CALL
    CHECK_EQ(c1403::sc61860Flow(0xE0), Flow::Call);   // CAL
    CHECK_EQ(c1403::sc61860Flow(0xFF), Flow::Call);
    CHECK_EQ(c1403::sc61860Flow(0x7A), Flow::Call);   // CASE1 pushes its return address
    CHECK_EQ(c1403::sc61860Flow(0x37), Flow::Return);   // RTN
    CHECK_EQ(c1403::sc61860Flow(0x79), Flow::Jump);   // JP
    CHECK_EQ(c1403::sc61860Flow(0x2C), Flow::Jump);   // JRP
    CHECK_EQ(c1403::sc61860Flow(0x2D), Flow::Jump);   // JRM
    CHECK_EQ(c1403::sc61860Flow(0x69), Flow::Jump);   // CASE2 jumps; CASE1 made it a call
    CHECK_EQ(c1403::sc61860Flow(0x28), Flow::Other);   // JRNZP: conditional
    CHECK_EQ(c1403::sc61860Flow(0x34), Flow::Other);   // PUSH
}

// The ROM disassemblies' lines: "[LABEL:] STATEMENT ; AAAA  BYTES [comment]",
// labels also on lines of their own, names by `=` (cuasm's syntax, since
// PC-1403-ROM-Dev ca318d5) or EQU (sc61's). The decoder writes
// numbers; the listing a name wherever it has one, CASE1's count in
// decimal: both sides compared by value.
TEST(decoder_reads_the_rom_dev_disassemblies_back) {
    const char* env = std::getenv("PC1403_ROM_DEV");
    const char* home = std::getenv("HOME");
    const std::filesystem::path root = env ? std::filesystem::path(env)
                                           : std::filesystem::path(home ? home : "") / "Development/sharp/PC-1403/PC-1403-ROM-Dev";
    const std::filesystem::path rom = root / "disasm/rom";
    SKIP_UNLESS(std::filesystem::is_directory(rom / "pc1403"), "PC-1403-ROM-Dev is not at hand");
    std::size_t files = 0, checked = 0;
    for (const char* name : {"pc1403/PC1403-INTROM.asm", "pc1403/PC1403-BANK08.asm", "pc1403/PC1403-BANK09.asm",
                             "pc1403/PC1403-BANK0A.asm", "pc1403/PC1403-BANK0B.asm", "pc1401/PC1401-CPU.asm",
                             "pc1401/PC1401-BAS.asm"}) {
        const std::string text = calcu::testing::readText(rom / name);
        if (text.empty()) continue;
        ++files;
        struct Line {
            std::uint16_t address;
            std::vector<std::uint8_t> bytes;
            std::string statement;
        };
        std::vector<Line> lines;
        std::map<std::string, std::uint64_t> symbols;
        std::vector<std::string> pending;   // labels waiting for their address
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto semi = line.find(';');
            std::string code = trim(line.substr(0, semi));
            if (code.empty() && semi == 0) continue;   // a comment line
            // A constant: `NAME = 0xHHHH` (cuasm), `NAME EQU $HHHH` (sc61).
            const auto eq = code.find(" = "), equ = code.find(" EQU ");
            if (eq != std::string::npos || equ != std::string::npos) {
                const bool cuasm = eq != std::string::npos;
                const std::string v = trim(code.substr(cuasm ? eq + 3 : equ + 5));
                symbols[trim(code.substr(0, cuasm ? eq : equ))] = std::stoul(v.substr(cuasm ? 2 : 1), nullptr, 16);
                continue;
            }
            if (const auto colon = code.find(':'); colon != std::string::npos && code.find(' ') > colon) {
                pending.push_back(code.substr(0, colon));
                code = trim(code.substr(colon + 1));
            }
            if (semi == std::string::npos || code.empty()) continue;
            std::istringstream tail(line.substr(semi + 1));
            std::string address, bytes;
            tail >> address >> bytes;
            if (address.size() != 4 || !isHex(address)) continue;
            const auto at = static_cast<std::uint16_t>(std::stoul(address, nullptr, 16));
            for (const std::string& p : pending) symbols[p] = at;
            pending.clear();
            // Mnemonics in upper case, as the decoder writes them (cuasm's sources: lower case).
            std::string statement = normalised(code);
            for (std::size_t i = 0; i < statement.size() && statement[i] != ' '; ++i)
                statement[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(statement[i])));
            // cuasm's names of three opcodes the decoder writes as sc61 does.
            for (const auto& [cuasm, sc61] : {std::pair<std::string, std::string>{"PTC", "CASE1"}, {"DTC", "CASE2"}, {"DATA", "MVWP"}})
                if (word(statement) == cuasm) statement = sc61 + statement.substr(cuasm.size());
            const std::string m = word(statement);
            if (m[0] == '.' || m == "DB" || m == "DL" || m == "DW" || m == "ORG" || !isHex(bytes) || bytes.size() % 2)
                continue;
            lines.push_back({at, hexBytes(bytes), statement});
        }
        // An operand's value: a name, $hex, 0xhex or a decimal number.
        auto value = [&](const std::string& s) -> std::optional<std::uint64_t> {
            if (s.empty()) return std::nullopt;
            if (s[0] == '$') return std::stoull(s.substr(1), nullptr, 16);
            if (s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0) return std::stoull(s.substr(2), nullptr, 16);
            if (s.find_first_not_of("0123456789") == std::string::npos) return std::stoull(s);
            const auto n = symbols.find(s);
            return n == symbols.end() ? std::nullopt : std::optional<std::uint64_t>(n->second);
        };
        auto operands = [&](const std::string& statement) {
            std::vector<std::optional<std::uint64_t>> out;
            const auto space = statement.find(' ');
            if (space == std::string::npos) return out;
            std::istringstream parts(statement.substr(space + 1));
            std::string part;
            while (std::getline(parts, part, ',')) out.push_back(value(trim(part)));
            return out;
        };
        for (const Line& l : lines) {
            const Sc61860Fetch fetch = [&l](std::uint16_t a) -> std::optional<std::uint8_t> {
                const std::uint16_t i = static_cast<std::uint16_t>(a - l.address);
                if (i >= l.bytes.size()) return std::nullopt;
                return l.bytes[i];
            };
            const c1403::Sc61860Instruction ins = decodeSc61860(l.address, fetch);
            const bool same = word(ins.text) == word(l.statement) && operands(ins.text) == operands(l.statement) &&
                              ins.cells == l.bytes.size();
            if (!same)
                std::fprintf(stderr, "  %s %04X: decoded \"%s\", listed \"%s\"\n", name, l.address, ins.text.c_str(),
                             l.statement.c_str());
            CHECK(same);
            ++checked;
        }
    }
    CHECK(files >= 5);
    CHECK(checked > 10000);
}
