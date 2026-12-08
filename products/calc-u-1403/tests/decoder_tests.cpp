// The debugger's SC61860 decoder (core/Debug/Sc61860Code: cuasm's decoder
// through libsharpdx, in cuasm syntax) against an independent assembler and
// the CPU core:
// - the SC61 cross assembler's listing tests/fixtures/sc61/opcodes.lst
//   (every opcode the SC61 takes with its operands, assembled once into
//   opcodes.lst and opcodes.bin): each instruction's bytes decode to the
//   listing's instruction, by name and operand values (the SC61 spells
//   CASE1, CASE2 and MVWP as ptc, dtc and data; where it writes DB, cuasm
//   writes .db, but for STH and CPID, which it knows), its labels as the
//   names;
// - where PC-1403-ROM-Dev is at hand ($PC1403_ROM_DEV, else
//   ~/Development/sharp/PC-1403/PC-1403-ROM-Dev), the PC-1403 and PC-1401
//   ROM disassemblies (cuasm sources), by the operands' values (they name
//   what the decoder writes as numbers);
// - the core: every opcode with sampled operand bytes at sampled addresses
//   (the top of memory too); a falling-through instruction's length is how
//   far the core moves the program counter. Where cuasm's own answer and
//   the debugger's differ, every such class is reported with its count,
//   and a class not listed here fails:
//     ptc-call   PTC: cuasm says it falls through (it does, to its DTC);
//                the debugger counts it as the call its DTC makes, for
//                step over and out
//     dtc-table  DTC right after a PTC: its cells take in the table (a
//                linear decode cannot tell it from code)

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
#include "Debug/Sc61860Code.hpp"
#include "TestHarness.hpp"
#include "sharpdx/SharpDx.hpp"
#include "testing/Files.hpp"

using calcu::machine::Flow;
using c1403::decodeSc61860Code;
using c1403::Sc61860Cell;

namespace {

const std::string kFixtures = "tests/fixtures/sc61/";

std::string trim(const std::string& s) {
    const auto b = s.find_first_not_of(" \t\r");
    if (b == std::string::npos) return {};
    return s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
}

// Runs of blanks as one space.
std::string normalised(const std::string& s) {
    std::string out;
    for (char c : trim(s)) {
        if (c == '\t') c = ' ';
        if (c == ' ' && !out.empty() && out.back() == ' ') continue;
        out += c;
    }
    return out;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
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

std::string word(const std::string& s) { return s.substr(0, s.find(' ')); }

// An instruction without its comment.
std::string code(const std::string& s) { return trim(s.substr(0, s.find(';'))); }

// An instruction's operands by value: a name, $hex, 0xhex or a decimal
// number; nullopt for one it cannot tell.
std::vector<std::optional<std::uint64_t>> operandValues(const std::string& statement,
                                                       const std::map<std::string, std::uint64_t>& symbols) {
    auto value = [&](const std::string& s) -> std::optional<std::uint64_t> {
        if (s.empty()) return std::nullopt;
        if (s[0] == '$') return std::stoull(s.substr(1), nullptr, 16);
        if (s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0) return std::stoull(s.substr(2), nullptr, 16);
        if (s.find_first_not_of("0123456789") == std::string::npos) return std::stoull(s);
        const auto n = symbols.find(s);
        return n == symbols.end() ? std::nullopt : std::optional<std::uint64_t>(n->second);
    };
    std::vector<std::optional<std::uint64_t>> out;
    const std::string c = code(statement);
    const auto space = c.find(' ');
    if (space == std::string::npos) return out;
    std::istringstream parts(c.substr(space + 1));
    std::string part;
    while (std::getline(parts, part, ',')) out.push_back(value(trim(part)));
    return out;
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

// The SC61's spelling of an instruction as cuasm's: CASE1, CASE2 and MVWP
// are ptc, dtc and data; DB stays .db, but for the two it has no mnemonic
// for that cuasm knows (STH, CPID: their operands as the DB's after the
// opcode).
std::string asCuasm(const ListingLine& ll) {
    const std::string m = word(ll.statement);
    if (m == "DB") {
        if (ll.bytes[0] == 0x33) return "sth";
        if (ll.bytes[0] == 0xD7) return "cpid " + code(ll.statement).substr(code(ll.statement).find(',') + 1);
        return ".db" + code(ll.statement).substr(2);
    }
    const std::map<std::string, std::string> renamed = {{"CASE1", "ptc"}, {"CASE2", "dtc"}, {"MVWP", "data"}};
    const auto r = renamed.find(m);
    return (r != renamed.end() ? r->second : lower(m)) + ll.statement.substr(m.size());
}

} // namespace

TEST(decoder_reads_the_sc61_listing_back) {
    const Listing l = readListing(calcu::testing::readText(kFixtures + "opcodes.lst"));
    const std::vector<std::uint8_t> image = calcu::testing::readBytes(kFixtures + "opcodes.bin");
    CHECK(!image.empty());
    CHECK_EQ(l.names.size(), std::size_t{6});
    constexpr std::uint16_t kBase = 0xE030;
    const Sc61860Cell fetch = [&](std::uint16_t a) -> std::optional<std::uint8_t> {
        if (a < kBase || a - kBase >= static_cast<int>(image.size())) return std::nullopt;
        return image[a - kBase];
    };
    const c1403::Sc61860Name names = [&](std::uint64_t a) {
        const auto n = l.names.find(a);
        return n == l.names.end() ? std::string() : n->second;
    };
    std::map<std::string, std::uint64_t> symbols;
    for (const auto& [a, n] : l.names) symbols[n] = a;
    std::size_t decoded = 0;
    std::vector<bool> seen(256);
    for (const ListingLine& ll : l.lines) {
        const std::string m = word(ll.statement);
        if (ll.bytes.empty() || m == "DL" || m == "DW") continue;   // directives, CASE2's table
        // The image holds what the listing shows.
        for (std::size_t i = 0; i < ll.bytes.size(); ++i) CHECK_EQ(fetch(ll.address + i).value_or(0), ll.bytes[i]);
        const auto ins = decodeSc61860Code(ll.address, fetch, names);
        CHECK(ins.has_value());
        if (!ins) continue;
        const std::string want = asCuasm(ll);
        const bool same = word(ins->text) == word(want) && operandValues(ins->text, symbols) == operandValues(want, symbols);
        if (!same)
            std::fprintf(stderr, "  %04X: decoded \"%s\", listed \"%s\" (\"%s\")\n", ll.address, ins->text.c_str(),
                         ll.statement.c_str(), want.c_str());
        CHECK(same);
        // A name where the listing has a label: ptc's return address, a jump's target.
        for (const auto& [a, n] : l.names)
            if (ll.statement.find("," + n) != std::string::npos || ll.statement.find(" " + n) != std::string::npos)
                CHECK(ins->text.find(n) != std::string::npos);
        // DTC's cells take in its two entries and the default.
        CHECK_EQ(ins->cells, m == "CASE2" ? 1u + 3 * 2 + 2 : static_cast<std::uint32_t>(ll.bytes.size()));
        seen[ll.bytes[0]] = true;
        ++decoded;
    }
    CHECK(decoded > 150);
    // Every opcode but the LP and CAL ranges' inner ones is in the fixture.
    for (unsigned op = 0; op < 256; ++op)
        if ((op < 0x80 || op > 0xBF) && op < 0xE0) CHECK(seen[op]);
}

TEST(decoder_spells_numbers_and_targets) {
    auto decoded = [](std::vector<std::uint8_t> code, std::uint16_t at = 0xE030, c1403::Sc61860Name names = {}) {
        const Sc61860Cell fetch = [&](std::uint16_t a) -> std::optional<std::uint8_t> {
            const std::uint16_t i = static_cast<std::uint16_t>(a - at);
            if (i >= code.size()) return std::nullopt;
            return code[i];
        };
        return decodeSc61860Code(at, fetch, names).value_or(calcu::machine::Decoded{"(none)", 0});
    };
    auto text = [&](std::vector<std::uint8_t> code, std::uint16_t at = 0xE030, c1403::Sc61860Name names = {}) {
        return decoded(std::move(code), at, std::move(names)).text;
    };
    CHECK_EQ(text({0x02, 0x0A}), std::string("lia 0x0A"));
    CHECK_EQ(text({0x10, 0x3C, 0x00}), std::string("lidp 0x3C00"));
    CHECK_EQ(text({0x28, 0x10}), std::string("jrnzp 0xE041"));   // from the opcode's address + 1
    CHECK_EQ(text({0x2D, 0x02}), std::string("jrm 0xE02F"));
    CHECK_EQ(text({0xFD, 0x48}), std::string("cal 0x1D48"));
    CHECK_EQ(text({0xA5}), std::string("lp 0x25"));
    CHECK_EQ(text({0x7A, 0x03, 0xE0, 0x50}), std::string("ptc 3, 0xE050"));
    CHECK_EQ(text({0x16}), std::string(".db 0x16 ; unknown opcode"));
    CHECK_EQ(text({0x33}), std::string("sth"));
    CHECK_EQ(text({0xD7, 0x80}), std::string("cpid 0x80"));
    // A name for an address, a number where none is given.
    const c1403::Sc61860Name names = [](std::uint64_t a) { return a == 0x1D48 ? std::string("FARCALL_08") : ""; };
    CHECK_EQ(text({0x78, 0x1D, 0x48}, 0xE030, names), std::string("call FARCALL_08"));
    CHECK_EQ(text({0x78, 0x1D, 0x4A}, 0xE030, names), std::string("call 0x1D4A"));
    CHECK_EQ(text({0xFD, 0x48}, 0xE030, names), std::string("cal FARCALL_08"));
    // A relative jump past an end of memory: cuasm writes the address the
    // assembler takes back (past FFFF, below 0), the target wraps as the
    // program counter does.
    CHECK_EQ(text({0x2C, 0x05}, 0xFFFC), std::string("jrp 0x10002"));
    CHECK_EQ(text({0x2D, 0x05}, 0x0002), std::string("jrm -0x2"));
    const auto wrapped = sharpdx::decode(sharpdx::Cpu::Sc61860, 0xFFFC, [](std::uint16_t a) {
        return a == 0xFFFC ? std::uint8_t(0x2C) : a == 0xFFFD ? std::uint8_t(0x05) : std::uint8_t(0);
    });
    CHECK(wrapped && wrapped->target == std::optional<std::uint16_t>(0x0002));
    // Cells past those given read 0, at the top of memory too.
    CHECK_EQ(text({0x79}), std::string("jp 0x0000"));
    CHECK_EQ(text({0x10, 0x12}, 0xFFFE), std::string("lidp 0x1200"));
    CHECK_EQ(decoded({0x10, 0x12}, 0xFFFE).cells, 3u);
    // DTC without its PTC is its opcode alone; after it, it takes in the
    // table: 2 entries of 3 cells and the 2 of the default.
    const Sc61860Cell none = [](std::uint16_t a) -> std::optional<std::uint8_t> {
        return a == 0x9000 ? std::optional<std::uint8_t>(0x69) : std::nullopt;
    };
    const auto dtc = decodeSc61860Code(0x9000, none);
    CHECK(dtc && dtc->cells == 1u && dtc->text == "dtc");
    CHECK_EQ(decoded({0x7A, 0x02, 0xE0, 0x50, 0x69}, 0xE030).cells, 4u);
    const std::vector<std::uint8_t> table{0x7A, 0x02, 0xE0, 0x50, 0x69, 0x41, 0xE0, 0x30, 0x42, 0xE0, 0x40, 0xE0, 0x50};
    const Sc61860Cell cells = [&table](std::uint16_t a) -> std::optional<std::uint8_t> {
        const std::uint16_t i = static_cast<std::uint16_t>(a - 0xE030);
        if (i >= table.size()) return std::nullopt;
        return table[i];
    };
    const auto withTable = decodeSc61860Code(0xE034, cells);
    CHECK(withTable && withTable->cells == 1u + 3 * 2 + 2);
}

TEST(decoder_flow_of_calls_and_returns) {
    CHECK_EQ(c1403::sc61860StepFlow(0x78), Flow::Call);   // CALL
    CHECK_EQ(c1403::sc61860StepFlow(0xE0), Flow::Call);   // CAL
    CHECK_EQ(c1403::sc61860StepFlow(0xFF), Flow::Call);
    CHECK_EQ(c1403::sc61860StepFlow(0x7A), Flow::Call);   // PTC pushes its return address
    CHECK_EQ(c1403::sc61860StepFlow(0x37), Flow::Return);   // RTN
    CHECK_EQ(c1403::sc61860StepFlow(0x79), Flow::Jump);   // JP
    CHECK_EQ(c1403::sc61860StepFlow(0x2C), Flow::Jump);   // JRP
    CHECK_EQ(c1403::sc61860StepFlow(0x2D), Flow::Jump);   // JRM
    CHECK_EQ(c1403::sc61860StepFlow(0x69), Flow::Jump);   // DTC jumps; PTC made it a call
    CHECK_EQ(c1403::sc61860StepFlow(0x28), Flow::Other);   // JRNZP: conditional
    CHECK_EQ(c1403::sc61860StepFlow(0x34), Flow::Other);   // PUSH
    // The cells the history keeps of an instruction.
    CHECK_EQ(c1403::sc61860Cells(0x10), 3u);   // LIDP
    CHECK_EQ(c1403::sc61860Cells(0x7A), 4u);   // PTC
    CHECK_EQ(c1403::sc61860Cells(0x69), 1u);   // DTC, without its table
    CHECK_EQ(c1403::sc61860Cells(0xE5), 2u);   // CAL
    CHECK_EQ(c1403::sc61860Cells(0xA5), 1u);   // LP
    CHECK_EQ(c1403::sc61860Cells(0x16), 1u);   // no opcode
}

namespace {

class CoreBus final : public c1403::Sc61860Bus {
public:
    std::uint8_t mem[65536]{};
    std::uint8_t read(std::uint16_t a) override { return mem[a]; }
    void write(std::uint16_t a, std::uint8_t v) override { mem[a] = v; }
    std::uint8_t inA() override { return 0; }
    std::uint8_t inB() override { return 0; }
    std::uint8_t testInputs() override { return 0; }
    bool keyHeld() override { return false; }
};

std::vector<std::uint8_t> memoryWith(std::uint16_t at, const std::vector<std::uint8_t>& code) {
    std::vector<std::uint8_t> m(65536);
    for (std::size_t i = 0; i < m.size(); ++i) m[i] = std::uint8_t(i * 37 + (i >> 8) * 11 + 5);
    for (std::size_t i = 0; i < code.size(); ++i) m[std::uint16_t(at + i)] = code[i];
    return m;
}

// How far the core moved the program counter over one instruction at `at`.
int coreAdvance(const std::vector<std::uint8_t>& mem, std::uint16_t at) {
    CoreBus bus;
    for (std::size_t i = 0; i < mem.size(); ++i) bus.mem[i] = mem[i];
    c1403::Sc61860 cpu{bus, 256'000};
    cpu.reset();
    cpu.setPc(at);
    cpu.setR(0x5C);
    cpu.step();
    return int(std::uint16_t(cpu.pc() - at));
}

Flow stepFlowOf(sharpdx::Flow f) {
    switch (f) {
    case sharpdx::Flow::Call:
    case sharpdx::Flow::CondCall:
    case sharpdx::Flow::Vector: return Flow::Call;
    case sharpdx::Flow::Return: return Flow::Return;
    case sharpdx::Flow::CondReturn: return Flow::CondReturn;
    case sharpdx::Flow::Jump:
    case sharpdx::Flow::Indirect: return Flow::Jump;
    default: return Flow::Other;
    }
}

} // namespace

TEST(decoder_lengths_match_the_core) {
    const std::vector<std::vector<std::uint8_t>> samples = {
        {0x00, 0x00, 0x00}, {0x12, 0x34, 0x56}, {0xFF, 0xFF, 0xFF}, {0x80, 0x7F, 0x01}, {0x05, 0xC0, 0x20},
    };
    // An ordinary address, one right above the CPU's own ROM (0000-1FFF, not
    // on the bus) and one whose operands wrap past FFFF.
    const std::uint16_t addresses[] = {0x8000, 0x2003, 0xFFFC};
    std::size_t decodes = 0, cored = 0;
    std::map<std::string, std::pair<std::size_t, std::string>> classes;
    for (unsigned op = 0; op < 256; ++op) {
        for (const auto& sample : samples) {
            for (std::uint16_t at : addresses) {
                std::vector<std::uint8_t> code{std::uint8_t(op)};
                code.insert(code.end(), sample.begin(), sample.end());
                const std::vector<std::uint8_t> mem = memoryWith(at, code);
                const Sc61860Cell cell = [&mem](std::uint16_t a) -> std::optional<std::uint8_t> { return mem[a]; };
                const auto d = decodeSc61860Code(at, cell);
                const auto raw = sharpdx::decode(sharpdx::Cpu::Sc61860, at, [&mem](std::uint16_t x) { return mem[x]; });
                ++decodes;
                if (!d || !raw) {
                    std::fprintf(stderr, "  %04X %02X: no decode\n", at, op);
                    testharness::failCount()++;
                    continue;
                }
                char e[200];
                std::snprintf(e, sizeof e, "%04X %02X %02X %02X: \"%s\" %u, cuasm \"%s\" %u", at, op, sample[0], sample[1],
                              d->text.c_str(), d->cells, raw->text.c_str(), raw->len);
                // The debugger's decode is cuasm's text; its cells and step
                // flow are cuasm's but for the classes above.
                if (d->text != raw->text) {
                    std::fprintf(stderr, "  text differs: %s\n", e);
                    testharness::failCount()++;
                }
                if (stepFlowOf(raw->flow) != c1403::sc61860StepFlow(std::uint8_t(op)) || raw->len != d->cells ||
                    raw->len != c1403::sc61860Cells(std::uint8_t(op))) {
                    const std::string cls = op == 0x7A ? "ptc-call" : op == 0x69 ? "dtc-table" : "other";
                    auto& c = classes[cls];
                    if (c.first++ == 0) c.second = e;
                }
                // The core is the reference for every length it can show.
                if (raw->flow == sharpdx::Flow::None) {
                    const int moved = coreAdvance(mem, at);
                    ++cored;
                    if (moved != int(d->cells)) {
                        std::fprintf(stderr, "  core moved %d: %s\n", moved, e);
                        testharness::failCount()++;
                    }
                }
            }
        }
    }
    std::printf("  SC61860: %zu decodes, %zu lengths run on the core\n", decodes, cored);
    for (const auto& [cls, c] : classes) {
        std::printf("    %zu resolved in the debugger, %s, e.g. %s\n", c.first, cls.c_str(), c.second.c_str());
        if (cls != "ptc-call" && cls != "dtc-table") {
            std::fprintf(stderr, "  a class of its own (%s): %s\n", cls.c_str(), c.second.c_str());
            testharness::failCount()++;
        }
    }
    CHECK_EQ(decodes, std::size_t{256 * 5 * 3});
    CHECK(cored > 2000);
}

// The ROM disassemblies' lines: "[LABEL:] STATEMENT ; AAAA  BYTES [comment]",
// labels also on lines of their own, names by `=`. The decoder writes
// numbers; the sources a name wherever they have one, ptc's count in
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
            // A constant: `NAME = 0xHHHH`.
            if (const auto eq = code.find(" = "); eq != std::string::npos) {
                const std::string v = trim(code.substr(eq + 3));
                symbols[trim(code.substr(0, eq))] = std::stoul(v.substr(2), nullptr, 16);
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
            const std::string statement = normalised(code);
            if (statement[0] == '.' || !isHex(bytes) || bytes.size() % 2) continue;
            lines.push_back({at, hexBytes(bytes), statement});
        }
        for (const Line& l : lines) {
            const Sc61860Cell fetch = [&l](std::uint16_t a) -> std::optional<std::uint8_t> {
                const std::uint16_t i = static_cast<std::uint16_t>(a - l.address);
                if (i >= l.bytes.size()) return std::nullopt;
                return l.bytes[i];
            };
            const auto ins = decodeSc61860Code(l.address, fetch);
            const bool same = ins && word(ins->text) == word(l.statement) &&
                              operandValues(ins->text, symbols) == operandValues(l.statement, symbols) &&
                              ins->cells == l.bytes.size();
            if (!same)
                std::fprintf(stderr, "  %s %04X: decoded \"%s\", listed \"%s\"\n", name, l.address,
                             ins ? ins->text.c_str() : "(none)", l.statement.c_str());
            CHECK(same);
            ++checked;
        }
    }
    CHECK(files >= 5);
    CHECK(checked > 10000);
}
