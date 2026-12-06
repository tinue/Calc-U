// The sc61 listing reader (app/Sc61Listing): the lines with bytes and the
// source lines sc61 printed for them, the bytes of long data lines, the
// MAP LIST's labels and equates, the main source the header names, and
// the harness debugger's symbol readers. On the listings of
// tests/fixtures/sc61/ (README.md there).

#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "Sc61Listing.hpp"
#include "TestHarness.hpp"
#include "debugger/Listing.hpp"

namespace {

using calcu::debugger::Listing;

const std::string kDir = "tests/fixtures/sc61/";

std::vector<std::uint8_t> fileBytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<std::uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

bool load(const std::string& name, Listing* out, std::string* error) {
    return calcu::debugger::loadListing(c1403::listingFormats1403(), kDir + name, out, error);
}

const calcu::debugger::ListingLine* at(const Listing& l, std::uint16_t addr) {
    for (const auto& line : l.lines)
        if (line.addr == addr) return &line;
    return nullptr;
}

} // namespace

TEST(sc61_listing_lines_source_and_symbols) {
    Listing l;
    std::string error;
    CHECK(load("dapdemo.lst", &l, &error));
    CHECK_EQ(l.format, std::string("sc61"));
    CHECK(l.files.size() == 1 && l.files[0] == calcu::debugger::absolutePath(kDir + "dapdemo.asm"));
    // Only the lines with bytes, each at its source line.
    CHECK_EQ(l.lines.size(), static_cast<std::size_t>(20));
    const auto* start = at(l, 0xE030);
    CHECK(start && start->line == 8 && start->bytes == (std::vector<std::uint8_t>{0x02, 0x05}));
    const auto* call = at(l, 0xE032);
    CHECK(call && call->line == 9 && call->bytes == (std::vector<std::uint8_t>{0x78, 0xE0, 0x4E}));
    const auto* data = at(l, 0xE055);
    CHECK(data && data->line == 29 && data->bytes == (std::vector<std::uint8_t>{0x00}));
    CHECK(!at(l, 0xE04E) || at(l, 0xE04E)->line == 23);   // SUB: the label's own line has no bytes
    CHECK(l.symbols.size() == 3 && l.symbols.at("START") == 0xE030 && l.symbols.at("SUB") == 0xE04E &&
          l.symbols.at("DATA") == 0xE055);
    // Every byte of the listing is the binary's, in order.
    std::vector<std::uint8_t> all;
    for (const auto& line : l.lines) all.insert(all.end(), line.bytes.begin(), line.bytes.end());
    CHECK(all == fileBytes(kDir + "dapdemo.bin"));
    CHECK(l.warnings.empty());
}

TEST(sc61_listing_long_data_lines_and_equates) {
    Listing l;
    std::string error;
    CHECK(load("data.lst", &l, &error));
    const auto* tab = at(l, 0xE030);
    CHECK(tab && tab->line == 6 && tab->bytes.size() == 12 && tab->bytes.back() == 0x0C);
    const auto* text = at(l, 0xE040);
    CHECK(text && text->line == 8 && std::string(text->bytes.begin(), text->bytes.end()) == "HELLO WORLD");
    CHECK(at(l, 0xE03C) && at(l, 0xE03C)->bytes.size() == 4);
    CHECK(l.symbols.at("X") == 0x40 && l.symbols.at("ENTRY") == 0xE04B);
    std::vector<std::uint8_t> all;
    for (const auto& line : l.lines) all.insert(all.end(), line.bytes.begin(), line.bytes.end());
    CHECK(all == fileBytes(kDir + "data.bin"));
}

TEST(sc61_listing_detected_by_its_header_only) {
    CHECK(c1403::detectSc61({"SC61860 ASSEMBLER Rev 0.04 - ASSEMBLY LIST OF [t.asm]"}));
    CHECK(!c1403::detectSc61({"SC61860 ASSEMBLER Rev 0.04 - MAP LIST OF [t.asm]"}));
    CHECK(!c1403::detectSc61({"; zasm: assemble \"t.asm\""}));
    Listing l;
    std::string error;
    CHECK(!load("dapdemo.asm", &l, &error) && !error.empty());   // a source is no listing
}

TEST(sc61_listing_source_given_and_no_code) {
    // The source given wins over the header's.
    calcu::debugger::ListingInput in;
    in.path = "/x/t.lst";
    in.source = "/y/main.asm";
    in.text = {"SC61860 ASSEMBLER Rev 0.04 - ASSEMBLY LIST OF [t.asm]", "00001:E030  37        4                   RTN     "};
    Listing l;
    std::string error;
    CHECK(c1403::parseSc61(in, &l, &error));
    CHECK(l.files.size() == 1 && l.files[0] == "/y/main.asm");
    CHECK(l.lines.size() == 1 && l.lines[0].line == 1);
    // A listing of comments alone has nothing to bind.
    in.text = {"SC61860 ASSEMBLER Rev 0.04 - ASSEMBLY LIST OF [t.asm]", "00001:0000                   ; nothing"};
    Listing empty;
    CHECK(!c1403::parseSc61(in, &empty, &error) && error.find("no code or symbols") != std::string::npos);
}

TEST(sc61_symbol_readers_of_the_harness_debugger) {
    const auto readers = c1403::symbolReaders1403();
    const std::vector<std::uint8_t> lst = fileBytes(kDir + "dapdemo.lst");
    int reading = 0;
    for (const auto* r : readers) {
        if (!r->reads("dapdemo.lst", lst)) continue;
        ++reading;
        std::string error;
        const auto table = r->read(lst, &error);
        CHECK(table && table->size() == 3);
    }
    CHECK_EQ(reading, 1);
    const std::string symbols = ".SYMBOLS:\nE030 START\n";
    const std::vector<std::uint8_t> table(symbols.begin(), symbols.end());
    CHECK(readers.front()->reads("t.sym", table) && !readers.back()->reads("t.sym", table));
}
