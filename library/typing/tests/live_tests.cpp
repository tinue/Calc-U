// Live input: held keys, keys held together, what live input drops, focus loss.
#include "TestHarness.hpp"
#include "TypingRig.hpp"

using namespace calcu::typing;
using namespace calcu::typing::test;

namespace {
bool notReady(const TypingTestMachine&) { return false; }
std::size_t count(const std::vector<std::string>& log, const std::string& what) {
    std::size_t n = 0;
    for (const auto& l : log)
        if (l.find(what) != std::string::npos) ++n;
    return n;
}
} // namespace

TEST(live_key_down_at_once_when_not_ready) {
    TypingRig r;
    r.run(100);
    r.m->readiness = notReady;   // a running program
    const std::size_t from = r.m->keyEvents().size();
    const auto t = r.ticks();
    r.screenDown("a");
    CHECK_EQ(r.log(from).size(), std::size_t(1));
    CHECK(r.log(from).size() > 0 && r.log(from)[0] == std::to_string(t) + " a down");
}

TEST(live_key_after_engine_hold_and_gap) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.key({"1"});
    const auto t = r.ticks();
    r.run(100);
    r.screenDown("b");   // inside the engine's press: right after its hold and gap
    CHECK_EQ(r.log(from).size(), std::size_t(1));
    r.run(3000);
    const auto log = r.log(from);
    CHECK(log.size() >= 3);
    if (log.size() < 3) return;
    CHECK_EQ(log[0], std::to_string(t) + " 1 down");
    CHECK(tickOf(log[1]) >= t + 1000 && tickOf(log[1]) < t + 1005);
    CHECK(log[2].find("b down") != std::string::npos);
    CHECK(tickOf(log[2]) >= tickOf(log[1]) + 500 && tickOf(log[2]) < tickOf(log[1]) + 505);
}

TEST(live_drops_waiting_but_finishes_must_finish) {
    TypingRig r;
    r.run(100);
    const std::size_t mark = r.m->keyEvents().size();
    r.paste("\xC3\xA9\xC3\xA9");   // é é: kbii, a, kbii each (the closing kbii must finish)
    r.run(100);                     // the first kbii of the first é is down
    CHECK_EQ(r.log(mark).size(), std::size_t(1));
    CHECK(r.log(mark).size() == 1 && r.log(mark)[0].find("kbii down") != std::string::npos);
    r.screenDown("b");
    r.screenUp("b");
    r.run(20'000);
    const auto log = r.log(mark);
    // kbii down/up, the closing kbii down/up, then b; a and the second é are dropped.
    CHECK_EQ(log.size(), std::size_t(6));
    CHECK_EQ(count(log, "kbii down"), std::size_t(2));
    CHECK_EQ(count(log, " a "), std::size_t(0));
    if (log.size() == 6) CHECK(log[4].find("b down") != std::string::npos);
}

// A shifted character typed fast: the next live key waits behind its
// sequence and drops none of it.
TEST(live_keeps_a_live_sequence) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.hostDown(letter('a', "KeyA", true));   // Shift+A: shift, then a
    r.hostUp("KeyA");
    r.run(100);                              // shift is down, a waits
    r.hostDown(digit('7', "Digit7"));
    r.hostUp("Digit7");
    r.run(20'000);
    const auto log = r.log(from);
    CHECK_EQ(log.size(), std::size_t(6));
    if (log.size() == 6) {
        CHECK(log[0].find("shift down") != std::string::npos);
        CHECK(log[2].find("a down") != std::string::npos);
        CHECK(log[4].find("7 down") != std::string::npos);
    }
}

TEST(live_input_stops_a_key_command) {
    TypingRig r;
    r.run(100);
    const auto k = r.key({"1", "2", "3"});
    r.run(200);
    r.screenDown("b");
    r.screenUp("b");
    r.run(10'000);
    const auto* rep = r.reply(k);
    CHECK(rep && !rep->done && rep->reason == kStoppedByKey);
}

TEST(held_until_let_go) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.hostDown(letter('a', "KeyA"));
    r.run(50'000);   // far longer than the minimum
    CHECK_EQ(r.log(from).size(), std::size_t(1));
    r.hostUp("KeyA");
    const auto t = r.ticks();
    CHECK_EQ(r.log(from).size(), std::size_t(2));
    CHECK(r.log(from).size() > 1 && r.log(from)[1] == std::to_string(t) + " a up");
}

TEST(let_go_before_start_is_one_min_press) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.key({"1"});
    r.screenDown("a");
    r.screenUp("a");   // let go before its press started
    r.run(10'000);
    const auto log = r.log(from);
    CHECK_EQ(log.size(), std::size_t(4));
    if (log.size() == 4) {
        CHECK(log[2].find("a down") != std::string::npos);
        CHECK(tickOf(log[3]) - tickOf(log[2]) >= 1000 && tickOf(log[3]) - tickOf(log[2]) < 1005);
    }
}

TEST(auto_repeat_ignored) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.hostDown(letter('c', "KeyC"));
    HostKeyEvent rep = letter('c', "KeyC");
    rep.autoRepeat = true;
    for (int i = 0; i < 5; ++i) {
        r.run(500);
        r.hostDown(rep);
    }
    r.hostUp("KeyC");
    r.run(2000);
    CHECK_EQ(r.log(from).size(), std::size_t(2));
}

// Rolled over (b down before a is up): b waits until a is up and the gap
// has passed, then is held as long as the user holds it.
TEST(rolled_over_key_waits_for_the_last) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.screenDown("a", 1);
    r.run(300);
    r.hostDown(digit('7', "Digit7"));
    r.screenDown("b", 2);
    CHECK_EQ(r.m->keysDown().size(), std::size_t(1));
    r.run(5000);
    CHECK_EQ(r.m->keysDown().size(), std::size_t(1));
    r.screenUp("a", 1);
    r.hostUp("Digit7");   // let go while it waits: one press of the minimum
    r.run(5000);
    r.screenUp("b", 2);
    r.run(5000);
    const auto log = r.log(from);
    CHECK_EQ(log.size(), std::size_t(6));
    if (log.size() == 6) {
        CHECK(log[0].find("a down") != std::string::npos && log[1].find("a up") != std::string::npos);
        CHECK(log[2].find("7 down") != std::string::npos && log[3].find("7 up") != std::string::npos);
        CHECK(log[4].find("b down") != std::string::npos && log[5].find("b up") != std::string::npos);
        CHECK(tickOf(log[2]) >= tickOf(log[1]) + 500 && tickOf(log[4]) >= tickOf(log[3]) + 500);
        CHECK(tickOf(log[3]) - tickOf(log[2]) == 1000);
    }
}

// A key that waited behind another also waits until the machine takes keys
// again (queuedWaitsForReadiness), as a typed press does.
TEST(waiting_live_key_waits_for_readiness) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.screenDown("a");
    r.screenDown("b", 2);   // behind a
    r.screenUp("a");
    r.screenUp("b", 2);
    r.m->readiness = notReady;   // busy with a
    r.run(10'000);
    CHECK_EQ(r.log(from).size(), std::size_t(2));
    r.m->readiness = nullptr;
    r.run(5'000);
    const auto log = r.log(from);
    CHECK_EQ(log.size(), std::size_t(4));
    if (log.size() == 4) CHECK(log[2].find("b down") != std::string::npos);
}

TEST(engine_never_overlaps) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.key({"1", "2", "3"});
    r.screenDown("a");   // a live key behind... drops them
    r.screenUp("a");
    r.run(100);
    r.key({"1", "2", "3"});
    r.run(20'000);
    const auto log = r.log(from);
    int down = 0;
    for (const auto& l : log) {   // never two keys down at once
        down += l.find(" down") != std::string::npos ? 1 : -1;
        CHECK(down <= 1);
    }
    CHECK_EQ(down, 0);
}

TEST(key_up_of_other_key_does_nothing) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.hostDown(letter('a', "KeyA"));
    r.run(2000);
    r.hostUp("KeyB");   // another key's up
    r.screenUp("a", 9);   // a pointer that holds nothing
    r.run(2000);
    CHECK_EQ(r.log(from).size(), std::size_t(1));
    r.hostUp("KeyA");
    CHECK_EQ(r.log(from).size(), std::size_t(2));
}

TEST(two_holders_one_key_down_until_last) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.screenDown("a", 1);
    r.hostDown(letter('a', "KeyA"));   // the same key of the machine
    r.run(2000);
    r.screenUp("a", 1);
    r.run(2000);
    CHECK_EQ(r.log(from).size(), std::size_t(1));
    r.hostUp("KeyA");
    CHECK_EQ(r.log(from).size(), std::size_t(2));
}

TEST(focus_lost_releases_after_min_keeps_typed_text) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.hostDown(letter('a', "KeyA"));
    const auto t = r.ticks();
    const auto k = r.key({"1", "2"});   // waits: a is down
    r.run(100);
    r.send("focus-lost");
    CHECK_EQ(r.log(from).size(), std::size_t(1));   // a: its minimum first
    r.run(10'000);
    const auto log = r.log(from);
    // a comes up after its minimum; then the waiting keys run, focus or not (1 and 2: down and up).
    CHECK_EQ(log.size(), std::size_t(6));
    CHECK(log.size() >= 2 && tickOf(log[1]) >= t + 1000 && tickOf(log[1]) < t + 1005);
    const auto* rep = r.reply(k);
    CHECK(rep && rep->done);
    CHECK(r.part.engine().idle());
}

// ── The mouse: a key's second function, the wheel ──

TEST(shifted_key_is_the_prefix_and_the_key) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.send("screen-key-shifted", Value::object({{"key", "a"}}));
    r.run(20'000);
    const auto log = r.log(from);
    CHECK_EQ(log.size(), std::size_t(4));
    CHECK(log.size() == 4 && log[0].find("shift down") != std::string::npos && log[2].find(" a down") != std::string::npos);
    r.send("screen-key-shifted", Value::object({{"key", "shift"}}));   // it has no second function
    r.run(20'000);
    CHECK_EQ(r.log(from).size(), std::size_t(4));
    const auto unknown = r.send("screen-key-shifted", Value::object({{"key", "nokey"}}));
    CHECK(r.reply(unknown) && !r.reply(unknown)->done);
}

TEST(wheel_presses_up_or_down_per_step) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.send("wheel", Value::object({{"steps", 1}}));
    r.run(5000);
    r.send("wheel", Value::object({{"steps", -1}}));
    r.run(5000);
    r.send("wheel", Value::object({{"steps", 0}}));
    r.run(5000);
    const auto log = r.log(from);
    CHECK_EQ(log.size(), std::size_t(4));
    CHECK_EQ(count(log, " b down"), std::size_t(1));
    CHECK_EQ(count(log, " c down"), std::size_t(1));
    CHECK(r.held().empty());
}

// A flick of the wheel leaves at most the press that is down and one more.
TEST(wheel_keeps_no_backlog) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    for (int i = 0; i < 20; ++i) r.send("wheel", Value::object({{"steps", -3}}));
    r.run(50'000);
    CHECK_EQ(count(r.log(from), " c down"), std::size_t(2));
}

TEST(wheel_stops_no_typed_text) {
    TypingRig r;
    r.run(100);
    const std::size_t from = r.m->keyEvents().size();
    r.paste("123");
    r.run(100);
    r.send("wheel", Value::object({{"steps", 1}}));
    r.run(50'000);
    const auto log = r.log(from);
    CHECK_EQ(count(log, " 3 down"), std::size_t(1));
    CHECK_EQ(count(log, " b down"), std::size_t(0));
}
