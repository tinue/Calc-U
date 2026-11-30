// The library's own topics.
#include "TestHarness.hpp"
#include "TestParts.hpp"

using namespace calcu::sessions;
using namespace calcu::sessions::test;

namespace {
Task<OperationResult> logging(OperationContext& c) {
    c.session().log("preset: line 1");
    co_await c.run(100);
    c.session().log("preset: line 2");
    co_return OperationResult{};
}
} // namespace

TEST(display_busy_notices_log_and_their_shapes) {
    Rig r;
    const auto* list = payloadAs<TopicList>(r.fe.reply(r.ask("topics"))->result);
    CHECK(list && list->topics.size() >= 4);
    if (!list || list->topics.size() < 4) return;
    CHECK(list->topics[0].name == kDisplayTopic && !list->topics[0].stream);
    CHECK(list->topics[1].name == kBusyTopic && !list->topics[1].stream);
    CHECK(list->topics[2].name == kNoticesTopic && list->topics[2].stream);
    CHECK(list->topics[3].name == kLogTopic && list->topics[3].stream);
    // busy carries whether an operation runs and the speed now.
    CHECK(r.fe.busy() && !r.fe.busy()->operationRuns && r.fe.busy()->speed == calcu::pacing::Speed::Regular);
    r.send("speed", Value::object({{"full", true}}));
    CHECK(r.fe.busy()->speed == calcu::pacing::Speed::Full);
    // display carries the machine's display output.
    r.build(calcu::machine::test::kDot);
    r.call();
    const auto* d = r.fe.state<DisplayState>(kDisplayTopic);
    CHECK(d && std::holds_alternative<calcu::machine::DotMatrixFrame>(d->output.frame));
    CHECK(d && sameDisplay(d->output, r.m->readDisplay()));
    const Value v = d->toValue();
    CHECK(v.find("frame") && *v.find("frame")->find("kind")->string() == "dots");
}

// A dot matrix's brightness reaches the display topic's value per dot (empty:
// a dot that is 1 at full strength), and a change of it alone is a new state.
TEST(display_value_carries_the_dots_brightness) {
    using calcu::machine::DisplayOutput;
    using calcu::machine::DotMatrixFrame;
    DisplayOutput a;
    a.frame = DotMatrixFrame{2, 1, {1, 0}, {}};
    const Value plain = DisplayState(a).toValue();
    const Value* light = plain.find("frame")->find("brightness");
    CHECK(light && light->elements() && light->elements()->empty());
    DisplayOutput b;
    b.frame = DotMatrixFrame{2, 1, {1, 0}, {1.0f, 0.25f}};
    const Value v = DisplayState(b).toValue();
    const auto* e = v.find("frame")->find("brightness")->elements();
    CHECK(e && e->size() == 2);
    if (!e || e->size() != 2) return;
    CHECK(*(*e)[0].real() == 1.0 && *(*e)[1].real() == 0.25);
    CHECK(!sameDisplay(a, b));
    DisplayOutput c = b;
    std::get<DotMatrixFrame>(c.frame).brightness[1] = 0.5f;
    CHECK(!sameDisplay(b, c));
    CHECK(sameDisplay(b, b));
}

TEST(notice_is_the_sentence_as_written) {
    Rig r;
    const std::string sentence = "The card could not be read: the file is empty.";
    r.send("tp.notice", Value::object({{"text", sentence}}));
    CHECK(r.fe.noticeSentences() == std::vector<std::string>{sentence});
    // Notices are not kept: a late listener gets none.
    TestFrontend late;
    r.session->listen(late);
    CHECK(late.noticeSentences().empty());
}

TEST(log_lines_from_library_and_product_part) {
    Rig r;
    r.build();
    r.part.operation = [](OperationContext& c) { return logging(c); };
    r.send("tp.log", Value::object({{"text", "unreadable: a.yaml"}}));
    r.send("tp.op");
    r.callWhileBusy();
    std::vector<std::string> lines;
    for (const auto& p : r.fe.mirror.takeAppended(kLogTopic)) lines.push_back(payloadAs<LogLine>(p)->text);
    CHECK(lines == (std::vector<std::string>{"unreadable: a.yaml", "preset: line 1", "preset: line 2"}));
}

// `log-level` sets what the log tells: a line at a level above it is left
// out; `log` lines are kept at every level.
TEST(log_level_leaves_out_the_lines_above_it) {
    Rig r;
    CHECK(r.fe.mirror.state(kLogLevelTopic));
    const auto level = [&] { return payloadAs<LogLevelState>(*r.fe.mirror.state(kLogLevelTopic))->level; };
    CHECK(level() == LogLevel::Off);
    r.send("tp.log-info", Value::object({{"text", "hidden"}}));
    r.send("tp.log", Value::object({{"text", "kept"}}));
    CHECK(r.fe.reply(r.send("log-level", Value::object({{"level", "info"}})))->done);
    CHECK(level() == LogLevel::Info);
    r.send("tp.log-info", Value::object({{"text", "shown"}}));
    const CallId loud = r.send("log-level", Value::object({{"level", "loud"}}));
    CHECK_EQ(r.fe.reply(loud)->reason, std::string("The log level is off, info or debug."));
    CHECK(level() == LogLevel::Info);   // a refusal changes nothing
    std::vector<std::string> lines;
    for (const auto& p : r.fe.mirror.takeAppended(kLogTopic)) lines.push_back(payloadAs<LogLine>(p)->text);
    CHECK(lines == (std::vector<std::string>{"kept", "shown"}));
}
