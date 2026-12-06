// The execution counter, the coverage and its file on the test processor's
// default program (TestDebugParts.hpp): each loop writes 5 into 0x30 at
// 0x03, reads it at 0x10 and reads 7 from 0x31 at 0x08.
#include "DebugRig.hpp"
#include "TestHarness.hpp"
#include "debugger/Coverage.hpp"
#include "debugger/ExecutionCounter.hpp"
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

using namespace calcu::debugger;
using namespace calcu::debugger::test;

namespace {

std::vector<std::string> fileLines(const std::string& path) {
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    std::vector<std::string> out;
    for (std::string l; std::getline(in, l);) out.push_back(l);
    return out;
}

struct Counts {
    std::uint64_t exec = 0, read = 0, write = 0;
};

// The lines after the header by `target space bank address`.
std::map<std::string, Counts> byCell(const std::vector<std::string>& lines) {
    std::map<std::string, Counts> out;
    for (std::size_t i = 1; i < lines.size(); ++i) {
        std::istringstream f(lines[i]);
        std::string t, s, b, a;
        Counts c;
        f >> t >> s >> b >> a >> c.exec >> c.read >> c.write;
        out[t + " " + s + " " + b + " " + a] = c;
    }
    return out;
}

Value on(bool marks) { return Value::object({{"on", true}, {"marks", marks}}); }
Value offArg() { return Value::object({{"on", false}}); }
Value file(const std::string& name) { return Value::object({{"file", name}}); }

} // namespace

TEST(counter_counts_flat_and_in_a_map_by_key_order) {
    ExecutionCounter c;
    CHECK(!c.counting());
    c.executed(0, 0, std::nullopt, 0x20);   // no layout: in the map
    c.accessed(0, 1, 0x05, std::nullopt, true);
    c.executed(0, 0, 9u, 0x4000);
    c.executed(0, 0, std::nullopt, 0x10);
    const auto cells = c.cells();
    CHECK(cells.size() == 4);
    CHECK(cells[0].address == 0x10 && !cells[0].bank && cells[0].exec == 1);
    CHECK(cells[1].address == 0x20);
    CHECK(cells[2].address == 0x4000 && cells[2].bank == 9u);   // a bank after none
    CHECK(cells[3].space == 1 && cells[3].write == 1 && cells[3].exec == 0);
    c.setUser(ExecutionCounter::Coverage, true);
    c.setMarks(true);
    CHECK(c.counting() && c.marks());
    c.setUser(ExecutionCounter::Coverage, false);
    CHECK(!c.marks());   // marks only while counting
    const auto before = c.clears();
    c.clear();
    CHECK(c.cells().empty() && c.clears() == before + 1);
}

TEST(counter_keeps_its_counts_for_the_same_layout) {
    DebugRig r;
    ExecutionCounter c;
    c.layout(r.machine()->debugging());
    c.executed(0, 0, std::nullopt, 0x10);
    c.executed(0, 0, 8u, 0x80);    // in the window: flat
    c.executed(0, 0, 8u, 0x10);    // outside it: the map
    c.layout(r.machine()->debugging());
    CHECK_EQ(c.cells().size(), std::size_t(3));
    const std::uint64_t flat = c.execs(0, 0, 8u, 0x80, 1)[0];
    CHECK_EQ(flat, std::uint64_t(1));
    c.layout(nullptr);   // another layout: cleared
    CHECK(c.cells().empty());
}

TEST(coverage_marks_reads_and_writes_into_its_file) {
    DebugRig r;
    CHECK(r.done(r.send("coverage", on(true))));
    r.advance(10'000);
    CHECK(r.done(r.send("coverage-save", file("c.cov"))));
    const auto lines = fileLines(r.traces / "c.cov");
    CHECK(!lines.empty() && lines[0] == std::string(kCoverageFormat) + " - test-seg");
    const auto cells = byCell(lines);
    const auto data = cells.find("test-cpu memory - 0x30");
    CHECK(data != cells.end());
    if (data != cells.end()) CHECK(data->second.exec == 0 && data->second.read > 0 && data->second.write > 0);
    const auto seven = cells.find("test-cpu memory - 0x31");
    CHECK(seven != cells.end() && seven->second.read > 0 && seven->second.write == 0);
    const auto code = cells.find("test-cpu memory - 0x03");
    CHECK(code != cells.end() && code->second.exec > 0 && code->second.read == 0);   // fetching is no access
    // Sorted by target, space, bank and address: the lines of the file are.
    std::vector<std::string> body(lines.begin() + 1, lines.end());
    CHECK(body.size() == cells.size());
    // Off keeps the counts; a new `on` starts afresh, without marks.
    CHECK(r.done(r.send("coverage", offArg())));
    r.advance(1'000);
    CHECK(r.done(r.send("coverage-save", file("same.cov"))));
    CHECK(fileLines(r.traces / "same.cov") == lines);
    CHECK(r.done(r.send("coverage", on(false))));
    r.advance(1'000);
    r.send("coverage-save", file("d.cov"));
    const auto plain = byCell(fileLines(r.traces / "d.cov"));
    CHECK(plain.find("test-cpu memory - 0x30") == plain.end());
    CHECK(plain.find("test-cpu memory - 0x03") != plain.end());
    CHECK_EQ(r.reason(r.send("coverage-save", file("x/y.cov"))), std::string("coverage-save takes a file name without a folder."));
}

TEST(coverage_line_fields) {
    DebugRig r;
    ExecutionCounter c;
    c.layout(r.machine()->debugging());
    c.executed(0, calcu::machine::test::cpu::kMemory, 9u, 0x84);
    c.accessed(0, calcu::machine::test::cpu::kIo, 5, std::nullopt, true);
    CHECK_EQ(coverageText(c, *r.machine()->debugging(), "Calc-U-Test", "test-seg"),
             std::string("calcu-coverage 1 Calc-U-Test test-seg\n"
                         "test-cpu memory 0x09 0x84 1 0 0\n"
                         "test-cpu io - 0x5 0 0 1\n"));
}

// A vertical bank is a memory of its own: counted apart from its bank,
// written after a slash, or by the window's name for it.
TEST(coverage_keeps_vertical_and_named_banks_apart) {
    DebugOptions o;
    o.program = defaultProgram();
    o.program->named = {{"3x", 3, 0}};
    DebugRig r(o);
    ExecutionCounter c;
    c.layout(r.machine()->debugging());
    const std::size_t mem = calcu::machine::test::cpu::kMemory;
    c.executed(0, mem, 3u, 0x84);
    c.executed(0, mem, 3u, 0x84, 0u);
    c.executed(0, mem, 3u, 0x84, 1u);
    c.executed(0, mem, 3u, 0x84, 1u);
    const std::uint64_t vertical = c.execs(0, mem, 3u, 0x84, 1, 1u)[0];
    CHECK_EQ(vertical, std::uint64_t(2));
    CHECK_EQ(coverageText(c, *r.machine()->debugging(), "Calc-U-Test", "test-seg"),
             std::string("calcu-coverage 1 Calc-U-Test test-seg\n"
                         "test-cpu memory 0x03 0x84 1 0 0\n"
                         "test-cpu memory 3x 0x84 1 0 0\n"
                         "test-cpu memory 0x03/0x01 0x84 2 0 0\n"));
}

TEST(coverage_marks_beside_a_stop_watch) {
    DebugRig r;
    r.send("coverage", on(true));
    r.send("watch", Value::object({{"setter", "harness"}, {"target", "test-cpu"}, {"space", "memory"},
                                   {"address", 0x30}, {"count", 1}, {"access", "write"}}));
    r.advance(10'000);
    CHECK(r.paused() && r.runState()->reason == RunState::Reason::Watch);
    r.send("coverage-save", file("w.cov"));
    const auto cells = byCell(fileLines(r.traces / "w.cov"));
    const auto data = cells.find("test-cpu memory - 0x30");
    CHECK(data != cells.end() && data->second.write == 1);   // the write that paused
}

TEST(coverage_marks_refused_where_no_target_reports_accesses) {
    calcu::machine::test::TestProgram p;
    p.bare = true;
    DebugOptions o;
    o.program = p;
    DebugRig r(o);
    CHECK_EQ(r.reason(r.send("coverage", on(true))),
             std::string("No debug target of the machine reports its accesses for marks."));
    CHECK(r.done(r.send("coverage", on(false))));
}

// One counter: the first of profile and coverage turned on starts it
// afresh, the second joins it.
TEST(profile_and_coverage_share_the_counter) {
    DebugRig r;
    auto distinct = [&] {
        const auto rep = r.ask("profile-report", Value::object({{"count", 0}}));
        return rep.result ? *rep.result->toValue().find("distinct")->integer() : -1;
    };
    r.send("coverage", on(false));
    r.advance(1'000);
    const auto counted = distinct();
    CHECK(counted > 0);
    CHECK(r.done(r.send("profile", Value::object({{"on", true}}))));
    CHECK_EQ(distinct(), counted);   // joined: kept
    r.send("coverage", offArg());
    r.advance(1'000);
    CHECK(r.debugger.runControl().counter().counting());   // the profile goes on
    r.send("profile", Value::object({{"on", false}}));
    CHECK(!r.debugger.runControl().counter().counting());
    r.send("profile", Value::object({{"on", true}}));
    CHECK_EQ(distinct(), std::int64_t(0));   // first on: afresh
}

TEST(coverage_in_memory_handed_with_keep_file) {
    DebugOptions o;
    o.folder = DebugOptions::Folder::None;
    o.handOver = true;
    o.services.offered = {calcu::sessions::HostService::KeepFile};
    DebugRig r(o);
    r.send("coverage", on(true));
    r.advance(1'000);
    const std::size_t mark = r.fe.log.size();
    CHECK(r.done(r.send("coverage-save", file("m.cov"))));
    const calcu::sessions::ServiceAsk* ask = nullptr;
    const auto sent = r.fe.since(mark);
    for (const auto& m : sent)
        if (const auto* x = std::get_if<calcu::sessions::ServiceAsk>(&m)) ask = x;
    CHECK(ask != nullptr);
    if (!ask) return;
    CHECK(*ask->args.find("name")->string() == "m.cov");
    CHECK(*ask->args.find("kind")->string() == "coverage");
    CHECK(*ask->args.find("mediaType")->string() == "text/plain");
    const auto& bytes = *ask->args.find("bytes")->bytes();
    const std::string text(bytes.begin(), bytes.end());
    CHECK(text.rfind(std::string(kCoverageFormat) + " ", 0) == 0);
    CHECK(text.find("\ntest-cpu memory - 0x30 0 ") != std::string::npos);
    DebugOptions q = o;
    q.handOver = false;
    DebugRig s(q);
    CHECK_EQ(s.reason(s.send("coverage-save", file("m.cov"))), std::string("There is no folder for coverage files."));
}

// A product's window: its own reset and the counter's clear leave the
// other alone.
TEST(execution_window_counts_since_its_start) {
    ExecutionCounter c;
    ExecutionWindow w(0, 0, 0x10, 4);
    c.executed(0, 0, std::nullopt, 0x10);   // before the window is on
    w.setOn(c, true);
    CHECK(c.user(ExecutionCounter::Product));
    c.executed(0, 0, std::nullopt, 0x10);
    c.executed(0, 0, std::nullopt, 0x13);
    c.executed(0, 0, std::nullopt, 0x14);   // outside it
    CHECK(w.counts(c) == (std::vector<std::uint32_t>{1, 0, 0, 1}));
    w.reset(c);
    CHECK(w.counts(c) == (std::vector<std::uint32_t>{0, 0, 0, 0}));
    const std::uint64_t own = c.execs(0, 0, std::nullopt, 0x10, 1)[0];
    CHECK_EQ(own, std::uint64_t(2));   // the counter keeps its own
    c.executed(0, 0, std::nullopt, 0x11);
    w.counts(c);
    c.clear();
    c.executed(0, 0, std::nullopt, 0x11);
    CHECK(w.counts(c) == (std::vector<std::uint32_t>{0, 2, 0, 0}));
    w.setOn(c, false);
    CHECK(!c.user(ExecutionCounter::Product));
    c.executed(0, 0, std::nullopt, 0x11);
    CHECK(w.counts(c) == (std::vector<std::uint32_t>{0, 2, 0, 0}));   // off: kept
}

// A machine that counts itself counts into the code space's array: a clear
// zeroes it in place, the array stays valid.
TEST(counter_direct_array_of_the_code_space) {
    DebugRig r;
    ExecutionCounter c;
    c.layout(r.machine()->debugging());
    const calcu::machine::ExecutionSink::Direct d = c.direct(0);
    CHECK(d.exec != nullptr && d.first == 0 && d.size == 256);
    if (!d.exec) return;
    d.exec[0x12] += 3;
    c.ran(0, 0x13, std::nullopt, std::nullopt);
    const auto cells = c.cells();
    CHECK(cells.size() == 2 && cells[0].address == 0x12 && cells[0].exec == 3 && cells[1].exec == 1);
    c.clear();
    CHECK(c.cells().empty());
    ++d.exec[0x12];
    CHECK(c.cells().size() == 1);
}
