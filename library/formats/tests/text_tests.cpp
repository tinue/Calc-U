// The text of the INSPECTOR's views (calcu::formats): box-drawn tables,
// hex dumps and sizes.
#include "TestHarness.hpp"
#include "formats/HexDump.hpp"
#include "formats/TextFormat.hpp"
#include "formats/TextTable.hpp"
#include <cstdint>
#include <string>
#include <vector>

using namespace calcu::formats;

TEST(text_table_draws_boxes_and_spans) {
    TextTable t({"Name", "Size"}, {TextTable::Align::Left, TextTable::Align::Right});
    t.addSpan("Built in");
    t.addRow({"RAM", "16K"});
    t.addRow({"Σ", "1"});
    const auto out = t.render();
    CHECK(out.size() == 8);
    CHECK(out[0] == "┌──────┬──────┐");
    CHECK(out[1] == "│ Name │ Size │");
    CHECK(out[2] == "├──────┴──────┤");  // the columns end above a span
    CHECK(out[3] == "│ Built in    │");
    CHECK(out[4] == "├──────┬──────┤");  // and start again below it
    CHECK(out[5] == "│ RAM  │  16K │");
    CHECK(out[6] == "│ Σ    │    1 │");  // a multi-byte character counts once
    CHECK(out[7] == "└──────┴──────┘");
    for (const std::string& l : out) CHECK(displayWidth(l) == 15);
}

TEST(text_table_widens_for_a_long_span) {
    TextTable t({"A", "B"});
    t.addSpan("a span longer than the columns");
    t.addRow({"x", "y"});
    const auto out = t.render();
    for (const std::string& l : out) CHECK(displayWidth(l) == displayWidth(out[0]));
}

TEST(hex_dump_folds_filler_rows) {
    std::vector<uint8_t> bytes(0x60, 0x00);
    bytes[0x00] = 'H';
    bytes[0x01] = 'I';
    bytes[0x3F] = 0xFF;
    bytes[0x50] = 0x41;
    const auto out = hexDump(bytes, 0xC000);
    CHECK(out.size() == 3);
    CHECK(out[0].rfind("C000: 48 49 00", 0) == 0);
    CHECK(out[0].find("HI..") != std::string::npos);
    CHECK(out[1] == "C010–C04F: (00/FF only)");
    CHECK(out[2].rfind("C050: 41", 0) == 0);
    CHECK(sizeLabel(0x4000) == "16K");
    CHECK(sizeLabel(197) == "197 B");
}

TEST(text_pieces_of_the_views) {
    CHECK(range(0x8000, 0x9FFF) == "8000–9FFF");
    CHECK(range(0x10000, 0x17FFF, 5) == "10000–17FFF");
    CHECK(bits(0x05, {{0, "A"}, {1, "B"}, {2, "C"}}) == "A C");
    CHECK(bits(0x00, {{0, "A"}}) == "—");
    CHECK(joinDots({"a", "b"}) == "a · b");
    const std::vector<std::string> want = {"── Pointers ──", "x"};
    CHECK(titled("Pointers", {"x"}) == want);
    const auto runs = scan(0x0000, 0x3FFF, 0x1000, [](std::uint16_t a) { return a < 0x2000 ? 1 : 2; });
    CHECK(runs.size() == 2 && runs[0].hi == 0x1FFF && runs[1].lo == 0x2000 && runs[1].who == 2);
}
