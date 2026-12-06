// Log watches and the watch log on the test processor's default program
// (TestDebugParts.hpp): each loop writes 5 into 0x30 at 0x03, reads it at
// 0x10 and reads 7 from 0x31 at 0x08.
#include "DebugRig.hpp"
#include "TestHarness.hpp"
#include "debugger/WatchLog.hpp"
#include <filesystem>
#include <fstream>
#include <set>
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

Value watchArgs(std::int64_t address, std::int64_t count, const char* access, const char* mode) {
    Value::Object o{{"setter", "harness"}, {"target", "test-cpu"}, {"space", "memory"},
                    {"address", address}, {"count", count}, {"access", access}};
    if (mode) o.push_back({"mode", mode});
    return Value(std::move(o));
}

Value file(const std::string& name) { return Value::object({{"file", name}}); }
Value off() { return Value::object({{"off", true}}); }

// The line without its cycle.
std::string rest(const std::string& l) { return l.substr(l.find(' ') + 1); }

} // namespace

TEST(log_watch_never_pauses_and_logs_every_hit) {
    DebugRig r;
    CHECK(r.done(r.send("watch-log", file("w.log"))));
    CHECK(r.done(r.send("watch", watchArgs(0x30, 2, "both", "log"))));
    const int states = r.fe.stateMessages(kRunStateTopic);
    const std::uint64_t before = r.target().retired();
    r.advance(10'000);
    CHECK(!r.paused() && !r.runState()->paused);
    CHECK_EQ(r.fe.stateMessages(kRunStateTopic), states);   // no pause, no run state sent
    const std::uint64_t ran = r.target().retired() - before;
    CHECK(r.done(r.send("watch-log", off())));
    const auto lines = fileLines(r.traces / "w.log");
    CHECK(!lines.empty() && lines[0] == kWatchLogFormat);
    // Three hits per loop of 10 instructions: write 0x30, read 0x30, read 0x31.
    CHECK(lines.size() > 1 && (lines.size() - 1) * 10 >= ran * 3 - 30 && (lines.size() - 1) * 10 <= ran * 3 + 30);
    std::set<std::string> kinds;
    std::uint64_t last = 0;
    for (std::size_t i = 1; i < lines.size(); ++i) {
        const std::uint64_t cycle = std::stoull(lines[i]);
        CHECK(cycle > last && cycle % calcu::machine::test::cpu::kCyclesPerInstruction == 0);   // when its instruction started
        last = cycle;
        kinds.insert(rest(lines[i]));
    }
    CHECK_EQ(kinds, (std::set<std::string>{"0x03 - test-cpu memory 0x30 w 0x05", "0x10 - test-cpu memory 0x30 r 0x05",
                                            "0x08 - test-cpu memory 0x31 r 0x07"}));
    // Off: no more lines.
    r.advance(1'000);
    CHECK_EQ(fileLines(r.traces / "w.log").size(), lines.size());
    // The listing names the mode.
    const auto listed = r.ask("watches", Value::object({{"setter", "harness"}}));
    CHECK(listed.done && listed.result);
    if (!listed.result) return;
    const Value v = listed.result->toValue();
    const auto* entries = v.find("entries") ? v.find("entries")->elements() : nullptr;
    CHECK(entries && entries->size() == 1 && *(*entries)[0].find("mode")->string() == "log");
}

TEST(stop_watch_pauses_beside_a_log_watch) {
    DebugRig r;
    r.send("watch-log", file("s.log"));
    r.send("watch", watchArgs(0x31, 1, "read", "log"));
    const Value stop = r.fe.reply(r.send("watch", watchArgs(0x30, 1, "write", nullptr)))->result->toValue();
    r.advance(10'000);
    const RunState* s = r.runState();
    CHECK(r.paused() && s->reason == RunState::Reason::Watch);
    CHECK(s->hits.size() == 1 && s->hits[0].id == static_cast<BreakpointId>(*stop.find("id")->integer()));
    CHECK_EQ(r.pc(), std::uint64_t(0x05));   // after the write at 0x03
    r.send("watch-log", off());
    for (std::size_t i = 1; i < fileLines(r.traces / "s.log").size(); ++i)
        CHECK_EQ(rest(fileLines(r.traces / "s.log")[i]), std::string("0x08 - test-cpu memory 0x31 r 0x07"));
    CHECK(r.done(r.send("watch", watchArgs(0x30, 1, "write", "stop"))));
    CHECK_EQ(r.reason(r.send("watch", watchArgs(0x30, 1, "write", "often"))), std::string("A watch's mode is stop or log."));
}

TEST(watch_log_ends_with_a_new_machine_one_at_a_time) {
    DebugRig r;
    r.traces.write("a.log", std::string(5000, 'x'));
    r.send("watch-log", file("a.log"));
    r.send("watch", watchArgs(0x30, 1, "write", "log"));
    r.advance(100);
    r.send("watch-log", file("b.log"));   // ends a.log
    const auto a = fileLines(r.traces / "a.log");
    CHECK(!a.empty() && a[0] == kWatchLogFormat && a.size() < 100);   // replaced
    r.advance(1'000);
    r.logLines();
    CHECK(r.done(r.load(pt::header() + "keys:\n  - wait: 10ms\n")));   // a preset loaded builds a new machine
    bool said = false;
    for (const auto& l : r.logLines()) said = said || l == "The watch log b.log ended: a new machine was built.";
    CHECK(said);
    const auto b = fileLines(r.traces / "b.log");
    CHECK(b.size() > 1 && b[0] == kWatchLogFormat);
    r.advance(1'000);
    CHECK_EQ(fileLines(r.traces / "b.log").size(), b.size());
    CHECK_EQ(r.reason(r.send("watch-log", file("x/y.log"))), std::string("watch-log takes a file name without a folder, or off."));
}

TEST(watch_log_in_memory_handed_with_keep_file) {
    DebugOptions o;
    o.folder = DebugOptions::Folder::None;
    o.handOver = true;
    o.services.offered = {calcu::sessions::HostService::KeepFile};
    DebugRig r(o);
    CHECK(r.done(r.send("watch-log", file("m.log"))));
    r.send("watch", watchArgs(0x30, 1, "write", "log"));
    r.advance(1'000);
    const std::size_t mark = r.fe.log.size();
    r.send("watch-log", off());
    const calcu::sessions::ServiceAsk* ask = nullptr;
    const auto sent = r.fe.since(mark);
    for (const auto& m : sent)
        if (const auto* x = std::get_if<calcu::sessions::ServiceAsk>(&m)) ask = x;
    CHECK(ask != nullptr);
    if (!ask) return;
    CHECK(*ask->args.find("name")->string() == "m.log");
    CHECK(*ask->args.find("kind")->string() == "watch-log");
    const auto& bytes = *ask->args.find("bytes")->bytes();
    const std::string text(bytes.begin(), bytes.end());
    CHECK(text.rfind(std::string(kWatchLogFormat) + "\n", 0) == 0);
    CHECK(text.find(" 0x03 - test-cpu memory 0x30 w 0x05\n") != std::string::npos);
    DebugOptions q = o;
    q.handOver = false;
    DebugRig s(q);
    CHECK_EQ(s.reason(s.send("watch-log", file("m.log"))), std::string("There is no folder for watch logs."));
}

// Absent fields are `-`; a bank has two digits, an address the digits of its space.
TEST(watch_log_line_fields) {
    DebugRig r;
    calcu::machine::WatchHit h;
    h.space = calcu::machine::test::cpu::kIo;
    h.address = 5;
    h.pc = 0x84;
    h.bank = 2;
    CHECK_EQ(watchLogLine(*r.machine()->debugging(), 0, h), std::string("- 0x84 0x02 test-cpu io 0x5 r -"));
    h.write = true;
    h.value = 0xa;
    h.bank.reset();
    h.cycle = 42;
    CHECK_EQ(watchLogLine(*r.machine()->debugging(), 0, h), std::string("42 0x84 - test-cpu io 0x5 w 0x0a"));
    h.bank = 3;   // a vertical bank after a slash
    h.vbank = 1;
    CHECK_EQ(watchLogLine(*r.machine()->debugging(), 0, h), std::string("42 0x84 0x03/0x01 test-cpu io 0x5 w 0x0a"));
}
