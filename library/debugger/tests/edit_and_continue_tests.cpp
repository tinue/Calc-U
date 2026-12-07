// A program in memory (debugger/CuasmListing's readCuasmRecord: a record
// with its bytes in `data`) and edit and continue (debugger/EditAndContinue:
// lines through the client's edits, the PC's way to the new program, the
// first moved label), as the DAP's `<p>/apply` uses them (docs/DAP.md).
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "TestHarness.hpp"
#include "debugger/CuasmListing.hpp"
#include "debugger/EditAndContinue.hpp"
#include "sessions/Json.hpp"

namespace {

using namespace calcu::debugger;
using calcu::sessions::Value;

// A record of one output at E030 with `bytes`, lines [addr, len, line] of
// main.asm, and labels [name, value, line].
Value record(const std::vector<std::uint8_t>& bytes, const std::vector<std::vector<int>>& lines,
             const std::vector<std::pair<std::string, std::vector<int>>>& labels, bool withData = true) {
    std::string json = R"({"format": "calcu-asm-debug", "version": 1, "cpu": "sc61860",
        "sources": [{"id": 0, "path": "main.asm"}, {"id": 1, "path": "inc/x.inc"}],
        "outputs": [{"bank": null, "file": "main.bin", "start": 57392, "size": )" +
                       std::to_string(bytes.size());
    if (withData) json += R"(, "data": ")" + calcu::sessions::base64(std::string(bytes.begin(), bytes.end())) + "\"";
    json += R"(}], "lines_fields": ["output", "run_addr", "len", "source", "line", "col"], "lines": [)";
    for (std::size_t i = 0; i < lines.size(); ++i)
        json += (i ? ", " : "") + std::string("[0, ") + std::to_string(lines[i][0]) + ", " + std::to_string(lines[i][1]) +
                ", 0, " + std::to_string(lines[i][2]) + ", 9]";
    json += R"(], "symbols": [{"name": "K", "value": 7, "bank": null, "kind": "const", "source": 0, "line": 1})";
    for (const auto& [name, v] : labels)
        json += R"(, {"name": ")" + name + R"(", "value": )" + std::to_string(v[0]) +
                R"(, "bank": null, "output": 0, "kind": "label", "source": 0, "line": )" + std::to_string(v[1]) + "}";
    json += "]}";
    return *calcu::sessions::parseJson(json);
}

// START: lia 5 (E030, line 8); call SUB (E032, line 9); rtn (E035, line 10); SUB: inca (E036, line 12); rtn (line 13)
CuasmProgram before() {
    CuasmProgram p;
    std::string why;
    CHECK(readCuasmRecord(record({0x02, 0x05, 0x78, 0xE0, 0x36, 0x37, 0x40, 0x37},
                                 {{0xE030, 2, 8}, {0xE032, 3, 9}, {0xE035, 1, 10}, {0xE036, 1, 12}, {0xE037, 1, 13}},
                                 {{"START", {0xE030, 8}}, {"SUB", {0xE036, 12}}}),
                          "/p", &p, &why));
    return p;
}

} // namespace

TEST(cuasm_record_in_memory_bytes_from_data_paths_from_dir) {
    const CuasmProgram p = before();
    CHECK_EQ(p.outputs.size(), std::size_t(1));
    CHECK_EQ(p.outputs[0].start, std::uint32_t(0xE030));
    CHECK_EQ(p.outputs[0].bytes.size(), std::size_t(8));
    CHECK_EQ(p.listing.files[0], std::string("/p/main.asm"));
    CHECK_EQ(p.listing.files[1], std::string("/p/inc/x.inc"));
    CHECK_EQ(p.listing.lines.size(), std::size_t(5));
    CHECK(p.listing.lines[1].bytes == (std::vector<std::uint8_t>{0x78, 0xE0, 0x36}));
    // Labels with their lines; a constant is a symbol, not a label.
    CHECK_EQ(p.labels.size(), std::size_t(2));
    CHECK_EQ(p.labels[1].name, std::string("SUB"));
    CHECK_EQ(p.labels[1].line, 12);
    CHECK(p.listing.symbols.count("K") == 1);
}

TEST(cuasm_record_in_memory_refusals) {
    CuasmProgram p;
    std::string why;
    CHECK(!readCuasmRecord(record({1, 2}, {{0xE030, 2, 8}}, {}, /*withData=*/false), "/p", &p, &why));
    CHECK_EQ(why, std::string("an output has no data"));
    CHECK(!readCuasmRecord(*calcu::sessions::parseJson(R"({"format": "x"})"), "/p", &p, &why));
    CHECK_EQ(why, std::string("not calcu-asm-debug"));
}

TEST(edit_and_continue_lines_through_the_edits) {
    // Two lines inserted before line 5; line 9 replaced by two; lines 20-21 deleted.
    const std::vector<LineEdit> edits{{5, 0, 2}, {9, 1, 2}, {20, 2, 0}};
    bool changed = false;
    CHECK_EQ(newLineOf(edits, 4, &changed).value_or(-1), 4);
    CHECK_EQ(newLineOf(edits, 5, &changed).value_or(-1), 7);
    CHECK_EQ(newLineOf(edits, 8, &changed).value_or(-1), 10);
    CHECK(!newLineOf(edits, 9, &changed) && changed);
    CHECK_EQ(newLineOf(edits, 10, &changed).value_or(-1), 13);
    CHECK(!newLineOf(edits, 21, &changed) && !changed);
    CHECK_EQ(newLineOf(edits, 22, &changed).value_or(-1), 23);
}

TEST(edit_and_continue_a_constant_changed_the_pc_stays) {
    const CuasmProgram old = before();
    // lia 6 instead of lia 5: same addresses, no edit on the PC's line.
    CuasmProgram now;
    std::string why;
    CHECK(readCuasmRecord(record({0x02, 0x06, 0x78, 0xE0, 0x36, 0x37, 0x40, 0x37},
                                 {{0xE030, 2, 8}, {0xE032, 3, 9}, {0xE035, 1, 10}, {0xE036, 1, 12}, {0xE037, 1, 13}},
                                 {{"START", {0xE030, 8}}, {"SUB", {0xE036, 12}}}),
                          "/p", &now, &why));
    const LineEdits edits{{"/p/main.asm", {{8, 1, 1}}}};
    const PcMove m = movePc(old.listing, now.listing, edits, 0xE036);
    CHECK(m.onProgram && m.refusal.empty());
    CHECK_EQ(m.to, std::uint16_t(0xE036));
    CHECK(!firstMovedLabel(old, now));
    // The PC on the changed line itself is refused.
    CHECK_EQ(movePc(old.listing, now.listing, edits, 0xE030).refusal, std::string("the PC's line main.asm:8 was changed"));
}

TEST(edit_and_continue_an_instruction_added_before_the_pc_moves_it) {
    const CuasmProgram old = before();
    // inca added as line 9 (E032): every later line one down and one byte on.
    CuasmProgram now;
    std::string why;
    CHECK(readCuasmRecord(record({0x02, 0x05, 0x40, 0x78, 0xE0, 0x37, 0x37, 0x40, 0x37},
                                 {{0xE030, 2, 8}, {0xE032, 1, 9}, {0xE033, 3, 10}, {0xE036, 1, 11}, {0xE037, 1, 13},
                                  {0xE038, 1, 14}},
                                 {{"START", {0xE030, 8}}, {"SUB", {0xE037, 13}}}),
                          "/p", &now, &why));
    const LineEdits edits{{"/p/main.asm", {{9, 0, 1}}}};
    // Stopped at SUB's rtn (E037, line 13 → 14, E038).
    const PcMove m = movePc(old.listing, now.listing, edits, 0xE037);
    CHECK(m.onProgram && m.refusal.empty());
    CHECK_EQ(m.newLine, 14);
    CHECK_EQ(m.to, std::uint16_t(0xE038));
    const std::optional<MovedLabel> moved = firstMovedLabel(old, now);
    CHECK(moved && moved->name == "SUB" && moved->by && *moved->by == 1);
    CHECK_EQ(movedLabelText(*moved),
             std::string("Labels moved by +1 from SUB (main.asm:12) on: return addresses on the stack and addresses kept "
                         "in RAM may be stale."));
    // Inside a line's bytes: the same offset (lia 5 stays at E030).
    CHECK_EQ(movePc(old.listing, now.listing, edits, 0xE031).to, std::uint16_t(0xE031));
    // The call's target moved, so its bytes did: the instruction under the PC changed.
    CHECK_EQ(movePc(old.listing, now.listing, edits, 0xE033).refusal,
             std::string("the instruction under the PC changed (main.asm:10)"));
    // A PC outside the program stays.
    CHECK(!movePc(old.listing, now.listing, edits, 0x1234).onProgram);
}

TEST(edit_and_continue_the_pcs_line_deleted_is_refused) {
    const CuasmProgram old = before();
    // Line 10 (rtn at E035) deleted: SUB comes one byte down.
    CuasmProgram now;
    std::string why;
    CHECK(readCuasmRecord(record({0x02, 0x05, 0x78, 0xE0, 0x35, 0x40, 0x37},
                                 {{0xE030, 2, 8}, {0xE032, 3, 9}, {0xE035, 1, 11}, {0xE036, 1, 12}},
                                 {{"START", {0xE030, 8}}, {"SUB", {0xE035, 11}}}),
                          "/p", &now, &why));
    const LineEdits edits{{"/p/main.asm", {{10, 1, 0}}}};
    CHECK_EQ(movePc(old.listing, now.listing, edits, 0xE035).refusal, std::string("the PC's line main.asm:10 was deleted"));
    // The call's bytes changed (its target moved): the instruction under the PC changed.
    CHECK_EQ(movePc(old.listing, now.listing, edits, 0xE032).refusal,
             std::string("the instruction under the PC changed (main.asm:9)"));
    // A label gone.
    CuasmProgram none = now;
    none.labels.pop_back();
    const std::optional<MovedLabel> gone = firstMovedLabel(old, none);
    CHECK(gone && gone->name == "SUB" && !gone->by);
    CHECK(movedLabelText(*gone).rfind("Label SUB (main.asm:12) is gone: return addresses", 0) == 0);
}
