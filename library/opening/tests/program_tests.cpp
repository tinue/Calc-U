// The library's program loading (opening/ProgramPart, ProgramFileKind,
// ProgramSection) on a product's loader, as the library's parts wire it:
// the two file kinds by content, the topic `program-opened` by a way with a
// window and the load at once in the harness, the requests and commands,
// their refusals while an operation runs, the preset section's read errors
// with their lines, and what the loader's capabilities leave out.
#include "MediaFixture.hpp"
#include "ProgramRig.hpp"
#include "TestHarness.hpp"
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

TEST(program_kinds_only_with_a_loader) {
    ProgramRig r({true, true}, false);
    if (!r.server) return;
    CHECK(r.product.libraryParts().program() == nullptr);
    CHECK(startsWith(r.line("open " + r.write("a.bas", "10 PRINT 1\n")), "refused: "));
    CHECK(!r.ask(kProgramKindRequest, programArgs("10 A=1\n")).done);
    CHECK(!r.command(kLoadBasicCommand, programArgs("10 A=1\n")).done);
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

TEST(type_basic_types_a_listing_in) {
    ProgramRig r;
    if (!r.server) return;
    CHECK(r.command(kTypeBasicCommand, programArgs("10 A=1\n20 B=2\n")).done);
    CHECK_EQ(r.loader.typedIn, std::vector<std::string>{"10 A=1\n20 B=2\n"});
    // Plain text is typed too; a line without a number is then not stored.
    CHECK(r.command(kTypeBasicCommand, programArgs("hello")).done);
    const sessions::ReplyMessage lost = r.command(kTypeBasicCommand, programArgs("10 A=1\nX=1\n"));
    CHECK(!lost.done);
    CHECK_EQ(lost.reason, std::string("a.bas: Not every line was stored: \"X=1\"."));
    CHECK_EQ(r.command(kTypeBasicCommand, programArgs("BAS")).reason,
             std::string("a.bas: Only a BASIC listing (text) can be typed in."));
    CHECK_EQ(r.command(kTypeBasicCommand, programArgs("")).reason, std::string("a.bas: The file is empty."));
}

// Paced, so that typing in runs over host calls: the media tests' window
// with the typing part and the program part.
TEST(program_calls_refused_while_an_operation_runs) {
    TestLoader loader;
    calcu::typing::test::TestTypingProduct typingProduct;
    calcu::typing::TypingPart typing(typingProduct);
    ProgramPart part(loader, typing);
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
    const sessions::CallId typingIn = f.session->send(f.id, sessions::Command{kTypeBasicCommand, programArgs("10 A=1\n")});
    CHECK(f.session->busy());
    const std::string busy = sessions::kAnotherOperationRuns;
    CHECK_EQ(send(kLoadBasicCommand, programArgs("10 A=1\n")), busy);
    CHECK_EQ(send(kTypeBasicCommand, programArgs("10 A=1\n")), busy);
    CHECK_EQ(send(kLoadCodeCommand, programArgs("COD 1", "c.prg")), busy);
    CHECK_EQ(ask(kProgramKindRequest, programArgs("10 A=1\n")), busy);
    CHECK_EQ(ask(kCodePlanRequest, programArgs("COD 1", "c.prg")), busy);
    CHECK(loader.basicLoaded.empty() && loader.codeLoaded.empty());
    f.callWhileBusy();
    const sessions::ReplyMessage* done = f.fe.reply(typingIn);
    CHECK(done && done->done);
    CHECK_EQ(loader.typedIn, std::vector<std::string>{"10 A=1\n"});
    // Free again.
    CHECK_EQ(send(kLoadBasicCommand, programArgs("10 A=1\n")), std::string());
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
                                                         "program:\n  file: a.bas\n  typed: true\n"
                                                         "program:\n  text: |\n    10 A=1\n\n    # a comment\n    20 B=2\n"
                                                         "program:\n  file: raw.bin\n  address: 0x300\n  length: 1\n"
                                                         "program:\n  file: c.prg\n");
    CHECK_EQ(r.line("preset " + preset), std::string("done\n"));
    CHECK_EQ(r.loader.basicLoaded, std::vector<std::string>{"10 PRINT 1\n"});
    CHECK_EQ(r.loader.typedIn, (std::vector<std::string>{"10 PRINT 1\n", "10 A=1\n20 B=2\n"}));
    CHECK_EQ(r.loader.codeLoaded, (std::vector<std::string>{"RAW 1 @0300 #1", "COD start"}));
    // The loader's refusal ends the preset, with the file as written.
    r.write("bad.bas", "10 bad\n");
    const std::string bad = r.write("b.test-seg", kHeader + "program:\n  file: bad.bas\n");
    CHECK(r.line("preset " + bad).find("bad.bas: It is damaged.") != std::string::npos);
}

TEST(program_section_read_errors_have_their_lines) {
    ProgramRig r;
    if (!r.server) return;
    r.write("a.bas", "10 PRINT 1\n");
    r.write("t.bas", "BAS");
    r.write("c.prg", "COD 1");
    r.write("e.bas", "");
    r.write("n.txt", "hello");
    const auto error = [&r](const std::string& body) {
        const std::string p = r.write("e.test-seg", kHeader + body);
        const std::string reply = r.line("preset " + p);
        const std::string prefix = "refused: " + p + ", ";
        return startsWith(reply, prefix) ? reply.substr(prefix.size(), reply.size() - prefix.size() - 1) : reply;
    };
    CHECK_EQ(error("program: a.bas\n"), std::string("line 3: program: is a block with file: or text:."));
    // A block's own line is that of its first key.
    CHECK_EQ(error("program:\n  file: a.bas\n  text: |\n    10 A=1\n"),
             std::string("line 4: program: takes exactly one of file: and text:."));
    CHECK_EQ(error("program:\n  file: a.bas\n  speed: 2\n"),
             std::string("line 5: program: has no field speed; its fields are file, text, typed, address and length."));
    CHECK_EQ(error("program:\n  text: |\n    10 A=1\n  typed: true\n"),
             std::string("line 4: program: text: is typed in; typed:, address: and length: go with file:."));
    CHECK_EQ(error("program:\n  text: |\n    # only\n"),
             std::string("line 4: program: text: needs the lines of a BASIC program below it."));
    CHECK_EQ(error("program:\n  file: a.bas\n  typed: maybe\n"), std::string("line 5: program: typed: is true or false."));
    CHECK_EQ(error("program:\n  file: c.prg\n  address: 0x10000\n"),
             std::string("line 5: program: address: is a number from 0 to &FFFF."));
    CHECK_EQ(error("program:\n  file: c.prg\n  length: many\n"), std::string("line 5: program: length: is a number of bytes."));
    CHECK_EQ(error("program:\n  file: t.bas\n  typed: true\n"),
             std::string("line 5: program: t.bas is tokenized BASIC; only a listing can be typed in (typed: true)."));
    CHECK_EQ(error("program:\n  file: c.prg\n  typed: true\n"),
             std::string("line 5: program: c.prg is machine code; only a BASIC listing can be typed in (typed: true)."));
    CHECK_EQ(error("program:\n  file: e.bas\n"), std::string("line 4: program: e.bas is empty."));
    CHECK_EQ(error("program:\n  file: n.txt\n"), std::string("line 4: program: n.txt is plain text, not a program."));
    CHECK_EQ(error("program:\n  file: a.bas\n  address: 0x300\n"),
             std::string("line 5: program: address: and length: go with machine code; a.bas is BASIC."));
    CHECK(startsWith(error("program:\n  file: missing.bas\n"), "line 4: "));
    CHECK(r.loader.basicLoaded.empty());
}

TEST(program_section_takes_only_what_the_loader_takes) {
    ProgramRig r({false, false});
    if (!r.server) return;
    r.write("a.bas", "10 PRINT 1\n");
    const auto error = [&r](const std::string& body) {
        const std::string p = r.write("e.test-seg", kHeader + body);
        const std::string reply = r.line("preset " + p);
        const std::string prefix = "refused: " + p + ", ";
        return startsWith(reply, prefix) ? reply.substr(prefix.size(), reply.size() - prefix.size() - 1) : reply;
    };
    CHECK_EQ(error("program:\n  text: |\n    10 A=1\n"),
             std::string("line 5: program: has no field text; its fields are file and address."));
    CHECK_EQ(error("program:\n  file: a.bas\n  typed: true\n"),
             std::string("line 5: program: has no field typed; its fields are file and address."));
    CHECK_EQ(error("program:\n  file: a.bas\n  length: 2\n"),
             std::string("line 5: program: has no field length; its fields are file and address."));
    CHECK_EQ(error("program: a.bas\n"), std::string("line 3: program: is a block with file:."));
    CHECK_EQ(error("program:\n  file: a.bas\n  address: 0x300\n"),
             std::string("line 5: program: address: goes with machine code; a.bas is BASIC."));
    // No typing in: no command for it.
    CHECK(!r.command(kTypeBasicCommand, programArgs("10 A=1\n")).done);
    CHECK(r.loader.typedIn.empty());
}
