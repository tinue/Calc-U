// The library's program loading (opening/ProgramPart, ProgramFileKind,
// ProgramSection) on a product's loader, as the library's parts wire it:
// the two file kinds by content, the topic `program-opened` by a way with a
// window and the load at once in the harness, the requests and commands,
// their refusals while an operation runs, the preset section's read errors
// with their lines, and what the loader's capabilities leave out.
#include "MediaFixture.hpp"
#include "ProgramRig.hpp"
#include "TestHarness.hpp"
#include "debugger/Inspector.hpp"
#include "TestPresetRules.hpp"
#include "TestProfiles.hpp"
#include "typing/TypingPart.hpp"
#include "sessions/LibraryTopics.hpp"

using namespace calcu::opening;
using namespace calcu::opening::test;
using calcu::sessions::Value;
namespace sessions = calcu::sessions;

namespace {

const std::string kHeader = "format-version: 2\nmodel: test-seg\n";

bool startsWith(const std::string& s, const std::string& p) { return s.rfind(p, 0) == 0; }

} // namespace

// ── The file kinds ─────────────────────────────────────────────────────

TEST(program_kinds_load_at_once_in_the_harness) {
    ProgramRig r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("open " + r.write("a.bas", "10 PRINT 1\n")), std::string("done 1\nfile-kind a.bas basic-program\n"));
    CHECK_EQ(r.loader.basicLoaded, std::vector<std::string>{"10 PRINT 1\n"});
    CHECK_EQ(r.line("open " + r.write("c.prg", "COD 1")),
             std::string("done 1\nfile-kind c.prg machine-code-program\n"));
    CHECK_EQ(r.loader.codeLoaded, std::vector<std::string>{"COD 1"});
    // A container: its first program.
    CHECK(startsWith(r.line("open " + r.write("t.tap", "TAPE\n10 A=1\n--\nCOD 2")), "done 1\nfile-kind t.tap basic-program"));
    CHECK_EQ(r.loader.basicLoaded.back(), std::string("10 A=1"));
    // Headerless code needs an address the harness cannot ask.
    CHECK_EQ(r.line("open " + r.write("raw.bin", "RAW 1")), std::string("refused: raw.bin: It needs an address.\n"));
    // The loader's refusal, with the file's name.
    CHECK_EQ(r.line("open " + r.write("bad.bas", "10 bad\n")), std::string("refused: bad.bas: It is damaged.\n"));
    // Headerless code by another name, and plain text: no program.
    CHECK(startsWith(r.line("open " + r.write("raw.rom", "RAW 1")), "refused: "));
    CHECK(startsWith(r.line("open " + r.write("note.txt", "hello")), "refused: "));
    CHECK_EQ(r.loader.codeLoaded.size(), std::size_t(1));
}

TEST(program_opened_by_a_way_with_a_window_is_a_topic) {
    ProgramRig r;
    if (!r.server) return;
    r.host().readTopic(kProgramOpenedTopic.value);   // what came before
    CHECK(r.drop("c.prg", "COD 1").done);
    CHECK(r.drop("t.tap", "TAPE\n10 A=1").done);
    const auto read = r.host().readTopic(kProgramOpenedTopic.value);
    CHECK(read.has_value());
    if (!read) return;
    CHECK_EQ(read->items.size(), std::size_t(2));
    if (read->items.size() != 2) return;
    const auto* code = sessions::payloadAs<ProgramOpenedPayload>(read->items[0]);
    const auto* basic = sessions::payloadAs<ProgramOpenedPayload>(read->items[1]);
    CHECK(code && basic);
    if (!code || !basic) return;
    CHECK_EQ(code->name, std::string("c.prg"));
    CHECK_EQ(code->kind, std::string("machine-code-program"));
    CHECK_EQ(TestLoader::text(code->bytes), std::string("COD 1"));
    CHECK_EQ(code->path, r.folder / "c.prg");
    CHECK_EQ(basic->kind, std::string("basic-program"));
    // The frontend's flow loads it: nothing is loaded yet.
    CHECK(r.loader.basicLoaded.empty());
    CHECK(r.loader.codeLoaded.empty());
}

// Load Program…'s file (`program`): routed by its content as a drop is, a
// preset refused (by its extension or its content), an assembly source
// refused where the product cannot assemble.
TEST(load_program_routes_by_content_and_refuses_a_preset) {
    ProgramRig r;
    if (!r.server) return;
    r.host().readTopic(kProgramOpenedTopic.value);   // what came before
    auto chosen = [&](const std::string& name, const std::string& content) {
        OpenRequest q{{OpenedFile{name, r.folder / name, TestLoader::bytes(content)}}, Way::Dialog};
        q.program = true;
        return r.command(kOpenCommand, q.toValue());
    };
    CHECK(chosen("code.bas", "COD 1").done);   // content over the name
    CHECK(chosen("list.txt", "10 PRINT 1\n").done);
    const auto read = r.host().readTopic(kProgramOpenedTopic.value);
    CHECK(read && read->items.size() == 2);
    if (read && read->items.size() == 2) {
        const auto* code = sessions::payloadAs<ProgramOpenedPayload>(read->items[0]);
        const auto* basic = sessions::payloadAs<ProgramOpenedPayload>(read->items[1]);
        CHECK(code && code->kind == "machine-code-program" && code->name == "code.bas");
        CHECK(basic && basic->kind == "basic-program");
    }
    const auto byName = chosen("p.test-seg", kHeader);
    CHECK(!byName.done);
    CHECK_EQ(byName.reason, std::string("p.test-seg is a preset; use Load Preset… to load it."));
    const auto byContent = chosen("p.txt", kHeader);
    CHECK_EQ(byContent.reason, std::string("p.txt is a preset; use Load Preset… to load it."));
    // The same preset by a drop is opened.
    r.write("p.test-seg", kHeader);
    CHECK(r.drop("p.test-seg", kHeader).done);
    // An assembly source, where the product has no assembler.
    const auto source = chosen("hello.asm", "  .org 0x100\n  ret\n");
    CHECK(!source.done);
    CHECK_EQ(source.reason, std::string("hello.asm is an assembly source, which this product cannot assemble."));
    CHECK_EQ(r.line("open " + r.write("h.asm", "  ret\n")),
             std::string("refused: h.asm is an assembly source, which this product cannot assemble.\n"));
    // A .asm the loader reads as a program is that program.
    CHECK(startsWith(r.line("open " + r.write("l.asm", "10 PRINT 2\n")), "done 1\nfile-kind l.asm basic-program"));
    // A drag of a .asm is taken.
    const auto wt = r.ask(kWouldTakeRequest, Value::object({{"name", "x.asm"}}));
    CHECK(wt.done);
    CHECK(r.loader.codeLoaded.empty());
}

// An assembly source assembles into its loadable file, which then opens as
// that file: by a way with a window as `program-opened` under the loadable
// file's name, in the harness loaded at once (`open` and `load-code`); a
// file it includes is read beside it; one that does not assemble is
// refused with the assembler's diagnostics; without its folder (a Web
// upload) it has only itself.
TEST(assembly_source_loads_as_its_loadable_file) {
    ProgramRig r;
    if (!r.server) return;
    r.loader.assembles = true;
    r.host().readTopic(kProgramOpenedTopic.value);   // what came before
    r.write("defs.inc", "start2");
    const std::string src = r.write("hello.asm", "inc defs.inc\n ret\n");
    OpenRequest q{{OpenedFile{"hello.asm", src, TestLoader::bytes("inc defs.inc\n ret\n")}}, Way::Dialog};
    q.program = true;
    CHECK(r.command(kOpenCommand, q.toValue()).done);
    CHECK_EQ(r.loader.assembled.size(), std::size_t(1));
    if (!r.loader.assembled.empty()) CHECK_EQ(r.loader.assembled.back(), src + " load debug");
    const auto read = r.host().readTopic(kProgramOpenedTopic.value);
    CHECK(read && read->items.size() == 1);
    if (read && read->items.size() == 1) {
        const auto* p = sessions::payloadAs<ProgramOpenedPayload>(read->items[0]);
        CHECK(p != nullptr);
        if (p) {
            CHECK_EQ(p->name, std::string("hello.prg"));
            CHECK_EQ(p->kind, std::string("machine-code-program"));
            CHECK_EQ(TestLoader::text(p->bytes), std::string("COD start2 ret"));
            CHECK_EQ(p->path, r.folder / "hello.prg");
        }
    }
    CHECK(r.loader.codeLoaded.empty());   // the frontend's flow loads it

    // The harness: `open` and `load-code` load at once.
    CHECK(startsWith(r.line("open " + src), "done 1\nfile-kind hello.asm assembly-source"));
    CHECK_EQ(r.loader.codeLoaded.size(), std::size_t(1));
    if (!r.loader.codeLoaded.empty()) CHECK_EQ(r.loader.codeLoaded.back(), std::string("COD start2 ret"));
    CHECK(startsWith(r.line("load-code " + src), "done"));
    CHECK_EQ(r.loader.codeLoaded.size(), std::size_t(2));

    // One that does not assemble: the diagnostics, nothing loaded.
    const std::string bad = r.write("bad.asm", "nop\nerr\n");
    const auto refused = r.drop("bad.asm", "nop\nerr\n");
    CHECK(!refused.done);
    CHECK_EQ(refused.reason, "bad.asm does not assemble: " + bad + ":2:1: error: `err` is no instruction");
    // The harness writes a reply on one line.
    CHECK_EQ(r.line("load-code " + bad),
             "refused: bad.asm does not assemble: " + bad + ":2:1: error: `err` is no instruction\n");
    // Many errors (a source of another assembler): the first and how many more; all of them in the app log.
    const std::string worse = r.write("worse.asm", "err\nnop\nerr\nerr\n");
    CHECK_EQ(r.drop("worse.asm", "err\nnop\nerr\nerr\n").reason,
             "worse.asm does not assemble: " + worse + ":1:1: error: `err` is no instruction\n"
             "(and 2 more errors; all of them are in the app log)");
    CHECK_EQ(r.loader.codeLoaded.size(), std::size_t(2));

    // An upload without its folder: only itself.
    OpenRequest web{{OpenedFile{"hello.asm", std::nullopt, TestLoader::bytes("inc defs.inc\n")}}, Way::Dialog};
    web.upload = true;
    web.program = true;
    const auto alone = r.command(kOpenCommand, web.toValue());
    CHECK(!alone.done);
    CHECK_EQ(alone.reason, std::string("hello.asm does not assemble: /hello.asm:1:5: error: defs.inc not found\n"
                                       "hello.asm was opened without its folder, so the files it includes cannot be "
                                       "read; put them into the source."));
    OpenRequest web2{{OpenedFile{"one.asm", std::nullopt, TestLoader::bytes(" ret\n")}}, Way::Drop};
    web2.upload = true;
    CHECK(r.command(kOpenCommand, web2.toValue()).done);
}

// An assembly source's `.usage` lines go with its loadable file to the
// frontend, which hands them back to `load-code`; there they stand in for
// the loader's advice. The harness's `load-code` of the source takes them
// itself.
TEST(assembly_source_usage_is_the_advice) {
    ProgramRig r;
    if (!r.server) return;
    r.loader.assembles = true;
    r.host().readTopic(kProgramOpenedTopic.value);   // what came before
    const std::string body = "use X=5: CALL &0200,X\nuse then press DEF A\n ret\n";
    const std::string src = r.write("go.asm", body);
    OpenRequest q{{OpenedFile{"go.asm", src, TestLoader::bytes(body)}}, Way::Dialog};
    q.program = true;
    CHECK(r.command(kOpenCommand, q.toValue()).done);
    const std::vector<std::string> usage{"X=5: CALL &0200,X", "then press DEF A"};
    const auto read = r.host().readTopic(kProgramOpenedTopic.value);
    CHECK(read && read->items.size() == 1);
    if (read && read->items.size() == 1) {
        const auto* p = sessions::payloadAs<ProgramOpenedPayload>(read->items[0]);
        CHECK(p && p->usage == usage);
    }

    // The frontend's load-code with them: they are the advice.
    Value::Array lines;
    for (const std::string& l : usage) lines.push_back(Value(l));
    const auto given = r.command(kLoadCodeCommand, programArgs("COD ret", "go.prg", {{"usage", Value(std::move(lines))}}));
    const auto* loaded = sessions::payloadAs<CodeLoadedReply>(given.result);
    CHECK(given.done && loaded);
    if (loaded) {
        CHECK(loaded->usage == usage);
        CHECK(loaded->callCommand.empty() && loaded->callNote.empty());
        CHECK(loaded->newCommand.empty() && loaded->newNote.empty());
    }
    // Each load's text goes to the INSPECTOR.
    r.host().readTopic(calcu::debugger::kInspectorTextTopic.value);   // what came before
    // Without them the loader's advice.
    const auto plain = r.command(kLoadCodeCommand, programArgs("COD ret", "dir/go.prg"));
    const auto* guessed = sessions::payloadAs<CodeLoadedReply>(plain.result);
    CHECK(guessed && guessed->usage.empty() && guessed->callCommand == "2");
    const auto text = r.host().readTopic(calcu::debugger::kInspectorTextTopic.value);
    CHECK(text && text->items.size() == 1);
    if (text && text->items.size() == 1) {
        const auto* t = sessions::payloadAs<calcu::debugger::InspectorText>(text->items[0]);
        CHECK(t && t->lines == (std::vector<std::string>{"go.prg: Loaded 7 bytes.", "Start it:", "  2"}));
    }
    if (loaded)
        CHECK(codeLoadedLines("go.prg", *loaded) ==
          (std::vector<std::string>{"go.prg: Loaded 7 bytes.", "Start it:", "  X=5: CALL &0200,X", "  then press DEF A"}));

    // The harness assembles the source itself.
    const std::string reply = r.line("load-code " + src);
    CHECK(reply.find("start: \n") != std::string::npos);
    CHECK(reply.find("start-usage: X=5: CALL &0200,X\nstart-usage: then press DEF A\n") != std::string::npos);
}

// How to start it, in the INSPECTOR: the file's start, typed or not; no
// start, only the guess; every line within the INSPECTOR's columns.
TEST(code_loaded_lines_start_and_width) {
    CodeLoadedReply r;
    r.summary = "Loaded 4 bytes at &C264";
    r.callCommand = "CALL &C264";
    r.callNote = "auto-run address from the file header";
    CHECK(codeLoadedLines("a.bin", r) ==
          (std::vector<std::string>{"a.bin: Loaded 4 bytes at &C264.", "Start it:", "  CALL &C264",
                                    "  auto-run address from the file header"}));
    r.started = true;
    CHECK(codeLoadedLines("a.bin", r) ==
          (std::vector<std::string>{"a.bin: Loaded 4 bytes at &C264.", "Start it:",
                                    "  It should have started automatically with CALL &C264 (auto-run address",
                                    "  from the file header)."}));
    r.usage = {"Read X after the run"};
    CHECK(codeLoadedLines("a.bin", r) ==
          (std::vector<std::string>{"a.bin: Loaded 4 bytes at &C264.", "Start it:",
                                    "  It should have started automatically.", "  Read X after the run"}));
    r.usage.clear();
    r.started = false;
    noStartGiven(r, "&C264");
    CHECK(r.callCommand.empty() && r.callNote == "The first byte is at &C264, maybe CALL &C264 does work.");
    r.newNote = std::string(300, 'x').replace(100, 1, " ").replace(200, 1, " ");
    const std::vector<std::string> lines = codeLoadedLines("a.bin", r);
    CHECK(lines.size() == 9 && lines[5] == "Start it:" &&
          lines[6] == "  No start address is given. Check the documentation of the program for" &&
          lines[7] == "  start instructions." && lines[8] == "  The first byte is at &C264, maybe CALL &C264 does work.");
    for (std::size_t i = 0; i < lines.size(); ++i)
        if (i < 2 || i > 4) CHECK(lines[i].size() <= kCodeLoadedColumns);   // 2-4: three words of 100 stand alone
}

TEST(program_kinds_only_with_a_loader) {
    ProgramRig r({true}, false);
    if (!r.server) return;
    CHECK(r.product.libraryParts().program() == nullptr);
    CHECK(startsWith(r.line("open " + r.write("a.bas", "10 PRINT 1\n")), "refused: "));
    CHECK(!r.ask(kProgramKindRequest, programArgs("10 A=1\n")).done);
    CHECK(!r.command(kLoadBasicCommand, programArgs("10 A=1\n")).done);
    // No harness commands of a loader.
    for (const char* c : {"program-kind", "load-basic", "load-code"})
        CHECK(startsWith(r.line(std::string(c) + " " + r.write("a.bas", "10 PRINT 1\n")), "refused: "));
    CHECK(startsWith(r.line("list-basic"), "refused: unknown command"));
    // No section `program:` either.
    const std::string preset = r.write("p.test-seg", kHeader + "program:\n  file: a.bas\n");
    CHECK(startsWith(r.line("preset " + preset), "refused: " + preset + ", line 3: "));
}

// ── Requests and commands ───────────────────────────────────────────────

TEST(program_kind_names_a_container_s_programs) {
    ProgramRig r;
    if (!r.server) return;
    const sessions::ReplyMessage m = r.ask(kProgramKindRequest, programArgs("TAPE\n10 A=1\n--\nCOD 2", "t.tap"));
    const auto* k = sessions::payloadAs<ProgramKindReply>(m.result);
    CHECK(m.done && k);
    if (!k) return;
    CHECK_EQ(k->program, std::string("basic-program"));
    CHECK_EQ(k->kind, std::string("tape"));
    CHECK_EQ(k->tapeFiles, (std::vector<std::string>{"P1", "P2"}));
    CHECK_EQ(k->tapeKinds, (std::vector<std::string>{"listing", "code"}));
    CHECK_EQ(k->tapePrograms, (std::vector<std::string>{"basic-program", "machine-code-program"}));
    // Headerless code is code only by its name.
    const sessions::ReplyMessage binReply = r.ask(kProgramKindRequest, programArgs("RAW", "x.bin"));
    const sessions::ReplyMessage romReply = r.ask(kProgramKindRequest, programArgs("RAW", "x.rom"));
    const auto* bin = sessions::payloadAs<ProgramKindReply>(binReply.result);
    const auto* rom = sessions::payloadAs<ProgramKindReply>(romReply.result);
    CHECK(bin && rom);
    if (bin && rom) {
        CHECK_EQ(bin->program, std::string("machine-code-program"));
        CHECK_EQ(rom->program, std::string(""));
    }
}

TEST(load_basic_takes_the_chosen_file) {
    ProgramRig r;
    if (!r.server) return;
    const std::string tapeText = "TAPE\n10 A=1\n--\n20 B=2";
    CHECK(r.command(kLoadBasicCommand, programArgs(tapeText, "t.tap", {{"file", Value(2)}})).done);
    CHECK_EQ(r.loader.basicLoaded, std::vector<std::string>{"20 B=2"});
    const sessions::ReplyMessage none = r.command(kLoadBasicCommand, programArgs(tapeText, "t.tap", {{"file", Value(3)}}));
    CHECK(!none.done);
    CHECK_EQ(none.reason, std::string("t.tap: There is no file 3."));
    const sessions::ReplyMessage bad = r.command(kLoadBasicCommand, programArgs("10 bad", "b.bas"));
    CHECK_EQ(bad.reason, std::string("b.bas: It is damaged."));
}

TEST(code_plan_asks_the_address_and_checks_it_as_typed) {
    ProgramRig r;
    if (!r.server) return;
    const auto plan = [&r](const std::string& address) {
        const sessions::ReplyMessage m =
            r.ask(kCodePlanRequest, programArgs("RAW 12", "x.bin", {{"address", Value(address)}}));
        const auto* p = sessions::payloadAs<CodePlanReply>(m.result);
        return p ? *p : CodePlanReply{};
    };
    CodePlanReply p = plan("");
    CHECK(p.needsAddress);
    CHECK_EQ(p.proposed, std::string("&0100"));
    CHECK_EQ(p.length, std::uint64_t(6));
    // No address the loader reads: the plan without one, refused with its hint.
    p = plan("zz");
    CHECK(!p.needsAddress);
    CHECK_EQ(p.refusal, std::string("Not a hex address."));
    CHECK_EQ(p.where, std::string());
    p = plan("&0300");
    CHECK(p.refusal.empty());
    CHECK_EQ(p.where, std::string("at &0300"));
    CHECK_EQ(plan("&F800").refusal, std::string("It does not fit."));
}

TEST(load_code_at_once_or_started_with_run) {
    ProgramRig r;
    if (!r.server) return;
    sessions::ReplyMessage m = r.command(kLoadCodeCommand, programArgs("RAW 1", "x.bin", {{"address", Value("&0300")}}));
    const auto* loaded = sessions::payloadAs<CodeLoadedReply>(m.result);
    CHECK(m.done && loaded);
    if (loaded) {
        CHECK_EQ(loaded->range, std::string("&0300"));
        CHECK(!loaded->started);
    }
    CHECK_EQ(r.command(kLoadCodeCommand, programArgs("RAW 1", "x.bin", {{"address", Value("q")}})).reason,
             std::string("x.bin: Not a hex address."));
    CHECK_EQ(r.command(kLoadCodeCommand, programArgs("RAW 1", "x.bin")).reason, std::string("x.bin: It needs an address."));
    // `run` without a place to start loads only.
    m = r.command(kLoadCodeCommand, programArgs("COD 1", "c.prg", {{"run", Value(true)}}));
    loaded = sessions::payloadAs<CodeLoadedReply>(m.result);
    CHECK(m.done && loaded && !loaded->started);
    // With one: the starting command is typed, then the wait for idle.
    const std::uint64_t before = r.server ? static_cast<calcu::machine::test::TestMachine&>(
                                                *r.session().context().machine()).presses()
                                          : 0;
    m = r.command(kLoadCodeCommand, programArgs("COD start", "c.prg", {{"run", Value(true)}}));
    loaded = sessions::payloadAs<CodeLoadedReply>(m.result);
    CHECK(m.done && loaded && loaded->started);
    CHECK(static_cast<calcu::machine::test::TestMachine&>(*r.session().context().machine()).presses() > before);
}

// The harness's program commands, the session's calls with the file's
// bytes; `load-code` takes the loader's length and code options only.
TEST(harness_program_commands) {
    ProgramLoader::Capabilities caps{true, {{"cpu", "a|b"}}};
    ProgramRig r(caps);
    if (!r.server) return;
    const std::string tap = r.write("t.tap", "TAPE\n10 A=1\n--\nCOD 2");
    CHECK_EQ(r.line("program-kind " + tap), std::string("done 3\nkind: tape\nfile 1: P1\nfile 2: P2\n"));
    CHECK_EQ(r.line("load-basic " + tap + " 1"), std::string("done\n"));
    CHECK_EQ(r.loader.basicLoaded.back(), std::string("10 A=1"));
    const std::string raw = r.write("x.bin", "RAW 1");
    CHECK(startsWith(r.line("load-code " + raw + " address=&0300 length=1 cpu=a"), "done 6\nrange: &0300\n"));
    CHECK_EQ(r.loader.codeLoaded.back(), std::string("RAW 1 @0300 #1"));
    // The file as given names it in a refusal.
    CHECK_EQ(r.line("load-code " + raw), "refused: " + raw + ": It needs an address.\n");
    CHECK_EQ(r.line("load-code " + raw + " fpu=a"), std::string("refused: unknown argument fpu=a\n"));
    CHECK_EQ(r.line("load-basic " + tap + " address=&0300"), std::string("refused: unknown argument address=&0300\n"));
    CHECK(r.line("load-code " + r.write("c.prg", "COD start") + " run").find("started: yes\n") != std::string::npos);
    CHECK_EQ(r.line("load-code"),
             std::string("refused: usage: load-code <file> [<n>] [address=<a>] [length=<l>] [cpu=<a|b>] [run]\n"));
    CHECK_EQ(r.line("program-kind /no/such/file"), std::string("refused: The file /no/such/file cannot be read.\n"));
    // Without a length the loader takes, `length=` is no argument.
    ProgramRig plain(ProgramLoader::Capabilities{});
    if (!plain.server) return;
    CHECK_EQ(plain.line("load-code " + plain.write("x.bin", "RAW 1") + " address=&0300 length=1"),
             std::string("refused: unknown argument length=1\n"));
}

// A product with a loader per model: each call goes to the running model's.
TEST(program_calls_go_to_the_running_model_s_loader) {
    ProgramRig r;
    if (!r.server) return;
    TestLoader other;
    other.caps = {};   // takes no length
    r.product.otherLoader = {calcu::machine::test::kDot, &other};
    const std::string a = r.write("a.bas", "10 A=1\n"), raw = r.write("x.bin", "RAW 1");
    CHECK_EQ(r.line("load-basic " + a), std::string("done\n"));
    CHECK_EQ(r.loader.basicLoaded.size(), std::size_t{1});
    CHECK_EQ(r.line("model test-dot"), std::string("done\n"));
    CHECK_EQ(r.line("load-basic " + a), std::string("done\n"));
    CHECK_EQ(r.loader.basicLoaded.size(), std::size_t{1});
    CHECK_EQ(other.basicLoaded.size(), std::size_t{1});
    CHECK_EQ(r.line("load-code " + raw + " address=&0300 length=1"), std::string("refused: unknown argument length=1\n"));
    CHECK_EQ(r.line("model test-seg"), std::string("done\n"));
    CHECK(startsWith(r.line("load-code " + raw + " address=&0300 length=1"), "done"));
    CHECK(other.codeLoaded.empty());
}

// `list-basic`: the loader's lines, or its reason.
TEST(harness_list_basic) {
    ProgramRig r;
    if (!r.server) return;
    CHECK_EQ(r.line("list-basic"), std::string("done\n"));   // no program: no lines
    CHECK_EQ(r.line("load-basic " + r.write("a.bas", "10 A=1\n20 END\n")), std::string("done\n"));
    CHECK_EQ(r.line("list-basic"), std::string("done 2\n10 A=1\n20 END\n"));
    CHECK_EQ(r.line("list-basic 1"), std::string("refused: usage: list-basic\n"));
    CHECK_EQ(r.line("load-basic " + r.write("u.bas", "10 unreadable\n")), std::string("done\n"));
    CHECK_EQ(r.line("list-basic"), std::string("refused: It can't be read.\n"));
}

// Paced, so that starting loaded code runs over host calls: the media
// tests' window with the typing part and the program part.
TEST(program_calls_refused_while_an_operation_runs) {
    TestLoader loader;
    calcu::typing::test::TestTypingProduct typingProduct;
    calcu::typing::TypingPart typing(typingProduct);
    calcu::presets::test::TestPresetRules rules;
    ProgramPart part([&loader](const calcu::machine::ModelId&) -> ProgramLoader& { return loader; },
                     [] { return calcu::machine::ModelId{}; }, typing, rules);
    part.setIdleBound(0.05);
    calcu::media::test::FixtureOptions o;
    o.hosting = sessions::Hosting::Paced;
    o.moreParts = [&](calcu::media::test::MediaFixture&) -> std::vector<sessions::SessionPart*> { return {&typing, &part}; };
    calcu::media::test::MediaFixture f(o);
    const auto ask = [&f](const sessions::RequestName& n, Value args) {
        const sessions::CallId c = f.session->ask(f.id, sessions::Request{n, std::move(args)});
        return f.fe.reply(c) ? f.fe.reply(c)->reason : std::string("no reply");
    };
    const auto send = [&f](const sessions::CommandName& n, Value args) {
        const sessions::CallId c = f.session->send(f.id, sessions::Command{n, std::move(args)});
        return f.fe.reply(c) ? f.fe.reply(c)->reason : std::string("no reply");
    };
    const sessions::CallId starting =
        f.session->send(f.id, sessions::Command{kLoadCodeCommand, programArgs("COD start", "c.prg", {{"run", Value(true)}})});
    CHECK(f.session->busy());
    const std::string busy = sessions::kAnotherOperationRuns;
    CHECK_EQ(send(kLoadBasicCommand, programArgs("10 A=1\n")), busy);
    CHECK_EQ(send(kLoadCodeCommand, programArgs("COD 1", "c.prg")), busy);
    CHECK_EQ(ask(kProgramKindRequest, programArgs("10 A=1\n")), busy);
    CHECK_EQ(ask(kCodePlanRequest, programArgs("COD 1", "c.prg")), busy);
    CHECK(loader.basicLoaded.empty());
    CHECK_EQ(loader.codeLoaded, std::vector<std::string>{"COD start"});
    f.callWhileBusy();
    const sessions::ReplyMessage* done = f.fe.reply(starting);
    CHECK(done && done->done);
    // Free again.
    CHECK_EQ(send(kLoadBasicCommand, programArgs("10 A=1\n")), std::string());

    // The GUIs' start (`wait: false`): done once the command is typed; the
    // idle rule is not even asked.
    const int asked = rules.seg.idleAsked + rules.dot.idleAsked;
    CHECK(asked > 0);   // the waiting start above asked it
    const sessions::CallId gui = f.session->send(
        f.id, sessions::Command{kLoadCodeCommand,
                                programArgs("COD start", "c.prg", {{"run", Value(true)}, {"wait", Value(false)}})});
    f.callWhileBusy();
    const sessions::ReplyMessage* typed = f.fe.reply(gui);
    CHECK(typed && typed->done);
    CHECK_EQ(rules.seg.idleAsked + rules.dot.idleAsked, asked);
    CHECK(!f.session->busy());
}

// ── The preset section ─────────────────────────────────────────────────

TEST(program_section_carries_out_file_and_text) {
    ProgramRig r;
    if (!r.server) return;
    r.write("a.bas", "10 PRINT 1\n");
    r.write("c.prg", "COD start");
    r.write("raw.bin", "RAW 1");
    const std::string preset = r.write("p.test-seg", kHeader +
                                                         "program:\n  file: a.bas\n"
                                                         "program:\n  text: |\n    10 A=1\n\n    # a comment\n    20 B=2\n"
                                                         "program:\n  file: raw.bin\n  address: 0x300\n  length: 1\n"
                                                         "program:\n  file: c.prg\n");
    CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
    // text: is loaded as a listing file is, its lines without the empty and the comment ones.
    CHECK_EQ(r.loader.basicLoaded, (std::vector<std::string>{"10 PRINT 1\n", "10 A=1\n20 B=2\n"}));
    CHECK_EQ(r.loader.codeLoaded, (std::vector<std::string>{"RAW 1 @0300 #1", "COD start"}));
    // The loader's refusal ends the preset, with the file as written.
    r.write("bad.bas", "10 bad\n");
    const std::string bad = r.write("b.test-seg", kHeader + "program:\n  file: bad.bas\n");
    CHECK(r.line("preset " + bad).find("bad.bas: It is damaged.") != std::string::npos);
    const std::string badText = r.write("c.test-seg", kHeader + "program:\n  text: |\n    10 bad\n");
    CHECK(r.line("preset " + badText).find("It is damaged.") != std::string::npos);
}

// The reply to a preset of `body`: "done\n", or its refusal without the
// "refused: <path>, " before it.
static std::string presetReply(ProgramRig& r, const std::string& body) {
    const std::string p = r.write("e.test-seg", kHeader + body);
    const std::string reply = r.line("preset " + p);
    const std::string prefix = "refused: " + p + ", ";
    return startsWith(reply, prefix) ? reply.substr(prefix.size(), reply.size() - prefix.size() - 1) : reply;
}

// An assembly source a preset names loads as its loadable file; the files
// it includes are read as the preset reads the files it names: beside the
// source in a folder, inside the bundle for a bundled preset.
TEST(program_section_assembles_a_source) {
    ProgramRig r;
    if (!r.server) return;
    r.loader.assembles = true;
    r.write("src/defs.inc", "start2");
    r.write("src/go.asm", "inc defs.inc\n ret\n");
    const std::string preset = r.write("p.test-seg", kHeader + "program:\n  file: src/go.asm\n");
    CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
    CHECK_EQ(r.loader.codeLoaded, (std::vector<std::string>{"COD start2 ret"}));
    CHECK(!r.loader.assembled.empty() && r.loader.assembled.back() == r.folder / "src/go.asm" + " load debug");

    // Bundled: cuasm sees it below "/", its path from the preset's folder.
    const auto& bundle = r.product.presetFolder();
    bundle.write("asm/src/defs.inc", "start3");
    bundle.write("asm/src/go.asm", "inc defs.inc\n ret\n");
    bundle.write("asm/go.test-seg", kHeader + "program:\n  file: src/go.asm\n");
    CHECK_EQ(r.line("preset examples:asm/go.test-seg"), std::string("done\n"));
    CHECK(r.loader.codeLoaded.size() == 2 && r.loader.codeLoaded.back() == "COD start3 ret");
    CHECK(r.loader.assembled.back() == "/src/go.asm load debug");

    // One that does not assemble, or whose include is missing: the
    // preset's error at its line, nothing loaded.
    r.write("bad.asm", "nop\nerr\n");
    r.write("lost.asm", "inc gone.inc\n");
    const auto error = [&r](const std::string& body) { return presetReply(r, body); };
    CHECK_EQ(error("program:\n  file: bad.asm\n"),
             "line 4: program: bad.asm does not assemble: " + r.folder / "bad.asm" +
                 ":2:1: error: `err` is no instruction");
    CHECK(startsWith(error("program:\n  file: lost.asm\n"), "line 4: program: lost.asm does not assemble: "));
    CHECK_EQ(r.loader.codeLoaded.size(), std::size_t(2));
    // A loader that cannot assemble says so.
    r.loader.assembles = false;
    CHECK_EQ(error("program:\n  file: src/go.asm\n"),
             std::string("line 4: program: go.asm is an assembly source, which this product cannot assemble."));
}

// A preset empties the INSPECTOR once it has built its machine; machine
// code it loads is there as Load Program…'s is: a source's `.usage` lines
// say how to start it (again, once it ran).
TEST(program_section_shows_the_load_in_the_inspector) {
    ProgramRig r;
    if (!r.server) return;
    r.loader.assembles = true;
    r.write("go.asm", "use X=2: CALL &0200,X\n ret\n");
    r.write("run.asm", "use X=2: CALL &0200,X\n start\n");
    r.write("raw.bin", "RAW ret");
    const auto shown = [&r](const std::string& program) {
        r.host().readTopic(calcu::debugger::kInspectorTextTopic.value);   // what came before
        const std::string p = r.write("i.test-seg", kHeader + "program:\n" + program);
        CHECK_EQ(r.line("preset " + p), std::string("done\n"));
        const auto text = r.host().readTopic(calcu::debugger::kInspectorTextTopic.value);
        if (!text || text->items.size() != 2) return std::vector<std::string>{"(not two)"};
        const auto* cleared = sessions::payloadAs<calcu::debugger::InspectorText>(text->items[0]);
        const auto* t = sessions::payloadAs<calcu::debugger::InspectorText>(text->items[1]);
        if (!cleared || !cleared->clear || !cleared->lines.empty() || !t || t->clear)
            return std::vector<std::string>{"(no clear first)"};
        return t->lines;
    };
    CHECK(shown("  file: go.asm\n") ==
          (std::vector<std::string>{"go.asm: Loaded 8 bytes.", "Start it:", "  X=2: CALL &0200,X"}));
    CHECK(shown("  file: run.asm\n") == (std::vector<std::string>{"run.asm: Loaded 10 bytes.", "Start it:",
                                                                  "  It should have started automatically.",
                                                                  "  X=2: CALL &0200,X"}));
    CHECK(shown("  file: raw.bin\n  address: &300\n") ==
          (std::vector<std::string>{"raw.bin: Loaded 7 bytes.", "Start it:", "  2"}));
}

// defines: gives the source's `NAME ?=` constants their values (cuasm's
// -D); a name the source does not take, or defines: without a source, is
// the preset's error at the defines: line.
TEST(program_section_defines_set_a_sources_constants) {
    ProgramRig r;
    if (!r.server) return;
    r.loader.assembles = true;
    r.write("go.asm", "def ENTRY\n ret\n");
    r.write("b.bas", "10 PRINT 2\n");
    const auto run = [&r](const std::string& body) { return presetReply(r, body); };
    CHECK_EQ(run("program:\n  file: go.asm\n  defines: { ENTRY: &7C01 }\n"), std::string("done\n"));
    CHECK_EQ(r.loader.codeLoaded.back(), std::string("COD ENTRY=31745 ret"));
    CHECK_EQ(r.loader.assembled.back(), r.folder / "go.asm" + " load debug -D ENTRY=31745");
    CHECK_EQ(run("program:\n  file: go.asm\n"), std::string("done\n"));
    CHECK_EQ(r.loader.codeLoaded.back(), std::string("COD ENTRY=0 ret"));
    CHECK_EQ(run("program:\n  file: go.asm\n  defines:\n    ENTRY: 1\n    ENTRY: 2\n"),
             std::string("line 7: Duplicate key 'ENTRY'."));
    CHECK_EQ(run("program:\n  file: go.asm\n  defines: { ENTRI: 1 }\n"),
             std::string("line 5: program: defines: go.asm has no ENTRI ?= …."));
    CHECK_EQ(run("program:\n  file: go.asm\n  defines: { ENTRY: x }\n"),
             std::string("line 5: program: defines: ENTRY: is a symbol's name and a number."));
    CHECK_EQ(run("program:\n  file: go.asm\n  defines: 3\n"),
             std::string("line 5: program: defines: is a block of NAME: number, for the source's NAME ?= …."));
    CHECK_EQ(run("program:\n  file: b.bas\n  defines: { ENTRY: 1 }\n"),
             std::string("line 5: program: defines: goes with an assembly source (file: X.asm); b.bas is none."));
    CHECK_EQ(run("program:\n  text: |\n    10 END\n  defines: { ENTRY: 1 }\n"),
             std::string("line 6: program: defines: goes with an assembly source (file: X.asm); text: is BASIC."));
}

// machine:, mem:, mem1:, mem2: stand in for the source's `.machine` and
// slot directives (cuasm's --machine, --mem…); like defines:, only for a
// source.
TEST(program_section_names_the_sources_machine_and_modules) {
    ProgramRig r;
    if (!r.server) return;
    r.loader.assembles = true;
    r.write("go.asm", " ret\n");
    r.write("b.bas", "10 PRINT 2\n");
    const auto run = [&r](const std::string& body) { return presetReply(r, body); };
    CHECK_EQ(run("program:\n  file: go.asm\n  machine: pc1500a\n  mem: ce163f\n  mem2: none\n"), std::string("done\n"));
    CHECK_EQ(r.loader.assembled.back(), r.folder / "go.asm" + " load debug --machine pc1500a --mem ce163f --mem2 none");
    CHECK_EQ(run("program:\n  file: go.asm\n  mem1: [ce161]\n"),
             std::string("line 5: program: mem1: names the module (ce163f; none: no module), in place of the source's .mem1."));
    CHECK_EQ(run("program:\n  file: b.bas\n  machine: pc1500\n"),
             std::string("line 5: program: machine: goes with an assembly source (file: X.asm); b.bas is none."));
}

TEST(program_section_read_errors_have_their_lines) {
    ProgramRig r;
    if (!r.server) return;
    r.write("a.bas", "10 PRINT 1\n");
    r.write("t.bas", "BAS");
    r.write("c.prg", "COD 1");
    r.write("e.bas", "");
    r.write("n.txt", "hello");
    const auto error = [&r](const std::string& body) { return presetReply(r, body); };
    CHECK_EQ(error("program: a.bas\n"), std::string("line 3: program: is a block with file: or text:."));
    // A block's own line is that of its first key.
    CHECK_EQ(error("program:\n  file: a.bas\n  text: |\n    10 A=1\n"),
             std::string("line 4: program: takes exactly one of file: and text:."));
    CHECK_EQ(error("program:\n  file: a.bas\n  speed: 2\n"),
             std::string("line 5: program: has no field speed; its fields are file, text, address, length, defines, machine, mem, mem1 and mem2."));
    CHECK_EQ(error("program:\n  file: a.bas\n  typed: true\n"),
             std::string("line 5: program: has no field typed; its fields are file, text, address, length, defines, machine, mem, mem1 and mem2."));
    CHECK_EQ(error("program:\n  text: |\n    10 A=1\n  address: 0x300\n"),
             std::string("line 6: program: address: and length: go with machine code; text: is BASIC."));
    // A text that is no listing is told when the preset is read, as a file is.
    CHECK_EQ(error("program:\n  text: |\n    hello\n"),
             std::string("line 5: program: text: is plain text, not a BASIC listing."));
    CHECK_EQ(error("program:\n  text: |\n    # only\n"),
             std::string("line 4: program: text: needs the lines of a BASIC program below it."));
    CHECK_EQ(error("program:\n  file: c.prg\n  address: 0x10000\n"),
             std::string("line 5: program: address: is a number from 0 to &FFFF."));
    CHECK_EQ(error("program:\n  file: c.prg\n  length: many\n"), std::string("line 5: program: length: is a number of bytes."));
    CHECK_EQ(error("program:\n  file: t.bas\n  address: 0x300\n"),
             std::string("line 5: program: address: and length: go with machine code; t.bas is BASIC."));
    CHECK_EQ(error("program:\n  file: e.bas\n"), std::string("line 4: program: e.bas is empty."));
    CHECK_EQ(error("program:\n  file: n.txt\n"), std::string("line 4: program: n.txt is plain text, not a program."));
    CHECK_EQ(error("program:\n  file: a.bas\n  address: 0x300\n"),
             std::string("line 5: program: address: and length: go with machine code; a.bas is BASIC."));
    CHECK(startsWith(error("program:\n  file: missing.bas\n"), "line 4: "));
    CHECK(r.loader.basicLoaded.empty());
}

TEST(program_section_takes_only_what_the_loader_takes) {
    ProgramRig r({false});
    if (!r.server) return;
    r.write("a.bas", "10 PRINT 1\n");
    const auto error = [&r](const std::string& body) { return presetReply(r, body); };
    CHECK_EQ(error("program:\n  file: a.bas\n  length: 2\n"),
             std::string("line 5: program: has no field length; its fields are file, text, address, defines, machine, mem, mem1 and mem2."));
    CHECK_EQ(error("program:\n  text: |\n    10 A=1\n  length: 2\n"),
             std::string("line 6: program: has no field length; its fields are file, text, address, defines, machine, mem, mem1 and mem2."));
    CHECK_EQ(error("program:\n  file: a.bas\n  address: 0x300\n"),
             std::string("line 5: program: address: goes with machine code; a.bas is BASIC."));
}

TEST(a_typed_hex_address) {
    CHECK(parseHexAddress("C0C5") == 0xC0C5u);
    CHECK(parseHexAddress(" &c0c5 ") == 0xC0C5u);
    CHECK(parseHexAddress("$40C5") == 0x40C5u);
    CHECK(parseHexAddress("0x7C01") == 0x7C01u);
    CHECK(!parseHexAddress(""));
    CHECK(!parseHexAddress("&"));
    CHECK(!parseHexAddress("12G4"));
    CHECK(!parseHexAddress("10000"));
    CodeChoice c;
    CHECK(addressArg(Value::object({{"address", Value(" ")}}), c).empty() && !c.address);
    CHECK_EQ(addressArg(Value::object({{"address", Value("x")}}), c), std::string("Not a hex address (&0000-&FFFF)."));
    CHECK(addressArg(Value::object({{"address", Value("&E030")}}), c).empty() && c.address == 0xE030u);
}
