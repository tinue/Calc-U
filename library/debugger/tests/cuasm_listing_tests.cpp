// The reader of cuasm's debug info (debugger/CuasmListing): lines with the
// file and line they name, their bytes from the output at their load
// address (a phase), the symbols of 16 bits, paths relative to the
// `.dbg.json`, and what it refuses. On fixtures/cuasm/phase.* (made by
// `cuasm --debug phase.asm`).
#include <cstdint>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "debugger/CuasmListing.hpp"
#include "debugger/tests/ListingLookup.hpp"

namespace {

using calcu::debugger::test::lineAt;

using namespace calcu::debugger;

const std::string kDir = std::string(CALCU_DEBUGGER_FIXTURES) + "/cuasm";

// A debug info given as text, read as if it were /x/t.dbg.json.
bool parseText(const std::string& json, Listing* out, std::string* error) {
    std::vector<std::string> text;
    std::string line;
    for (char c : json) {
        if (c == '\n') { text.push_back(line); line.clear(); }
        else line += c;
    }
    text.push_back(line);
    return parseCuasm("/x/t.dbg.json", text, out, error);
}

} // namespace

TEST(cuasm_listing_lines_phase_and_symbols) {
    Listing l;
    std::string error;
    CHECK(loadListing(kDir + "/phase.dbg.json", &l, &error));
    CHECK_EQ(l.format, std::string("cuasm"));
    CHECK(l.files.size() == 1 && l.files[0] == absolutePath(kDir + "/phase.asm"));
    CHECK_EQ(l.lines.size(), std::size_t(4));
    const auto* start = lineAt(l, 0x8000);
    CHECK(start && start->line == 5 && start->file == 0 && start->bytes == (std::vector<std::uint8_t>{1, 2}));
    // In the phase: run addresses, the bytes from the load position 8002.
    const auto* run = lineAt(l, 0x7000);
    CHECK(run && run->line == 7 && run->bytes == (std::vector<std::uint8_t>{3}));
    const auto* more = lineAt(l, 0x7001);
    CHECK(more && more->line == 8 && more->bytes == (std::vector<std::uint8_t>{4, 5}));
    const auto* end = lineAt(l, 0x8005);
    CHECK(end && end->line == 10 && end->bytes == (std::vector<std::uint8_t>{6}));
    // BIG (0x12345) is no address.
    CHECK(l.symbols.size() == 4 && l.symbols.at("START") == 0x8000 && l.symbols.at("RUN") == 0x7000 &&
          l.symbols.at("END") == 0x8005 && l.symbols.at("SMALL") == 0x40 && !l.symbols.count("BIG"));
    CHECK(l.warnings.empty());
}

TEST(cuasm_listing_detected_by_its_format) {
    CHECK(detectCuasm({"{", "  \"format\": \"calcu-asm-debug\","}));
    CHECK(!detectCuasm({"SC61860 ASSEMBLER Rev 0.04 - ASSEMBLY LIST OF [t.asm]"}));
    CHECK(!detectCuasm({"{", "  \"format\": \"something-else\","}));
    Listing l;
    std::string error;
    CHECK(!loadListing(kDir + "/phase.asm", &l, &error) && !error.empty());   // a source is no listing
}

TEST(cuasm_listing_refusals) {
    const std::string head = "{\"format\": \"calcu-asm-debug\", \"version\": ";
    const std::string sources = ", \"sources\": [{\"id\": 0, \"path\": \"t.asm\"}]";
    Listing l;
    std::string error;
    CHECK(!parseText(head + "2" + sources + "}", &l, &error) && error.find("version 2 is not read") != std::string::npos);
    l = {};
    CHECK(!parseText(head + "1, \"sources\": []}", &l, &error) && error.find("no sources") != std::string::npos);
    l = {};
    CHECK(!parseText(head + "1" + sources + ", \"outputs\": [{\"file\": \"missing.bin\", \"start\": 0, \"size\": 1}]}",
                     &l, &error) &&
          error.find("cannot read the output /x/missing.bin") != std::string::npos);
    l = {};
    CHECK(!parseText(head + "1" + sources + "}", &l, &error) && error.find("no code or symbols") != std::string::npos);
    l = {};
    CHECK(!parseText("{\"format\": \"calcu-asm-debug\", \"version\": 1,", &l, &error) &&
          error.find("not JSON") != std::string::npos);
    // Symbols alone are a listing; the source path is relative to the debug info.
    l = {};
    CHECK(parseText(head + "1" + sources + ", \"symbols\": [{\"name\": \"K\", \"value\": 7}]}", &l, &error));
    CHECK(l.files.size() == 1 && l.files[0] == absolutePath("/x/t.asm") && l.symbols.at("K") == 7);
}

// How the program starts: `entry`, `usage` and `breakpoints`; a record
// without `breakpoints` (an older cuasm) says nothing.
TEST(cuasm_listing_start_metadata) {
    const std::string head = "{\"format\": \"calcu-asm-debug\", \"version\": 1, \"sources\": [{\"id\": 0, \"path\": \"t.asm\"}], "
                             "\"symbols\": [{\"name\": \"K\", \"value\": 7}]";
    Listing l;
    std::string error;
    CHECK(parseText(head + ", \"entry\": null, \"usage\": []}", &l, &error));
    CHECK(!l.program);
    l = {};
    CHECK(parseText(head + ", \"entry\": null, \"usage\": [\"CALL &7C01,X\"], \"breakpoints\": [{\"value\": 31745, "
                           "\"bank\": null}, {\"value\": 7, \"bank\": 2}]}",
                    &l, &error));
    CHECK(l.program && !l.program->hasEntry && l.program->usage == std::vector<std::string>{"CALL &7C01,X"} &&
          l.program->breakpoints == (std::vector<std::uint16_t>{0x7C01, 7}));
    l = {};
    CHECK(parseText(head + ", \"entry\": 16581, \"usage\": [], \"breakpoints\": []}", &l, &error));
    CHECK(l.program && l.program->hasEntry && l.program->usage.empty() && l.program->breakpoints.empty());
    l = {};
    CHECK(!parseText(head + ", \"breakpoints\": [{\"value\": 65536}]}", &l, &error) &&
          error.find("a breakpoint that is no address") != std::string::npos);
}
