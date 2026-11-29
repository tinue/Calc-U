// A product that gives no preset rules: every command and request of the
// presets is refused, nothing reads through the missing rules.
#include "PresetRig.hpp"
#include "TestHarness.hpp"

using namespace calcu::presets;
using namespace calcu::presets::test;

namespace {
RigOptions noRules() {
    RigOptions o;
    o.rules = false;
    return o;
}
const std::string kRefusal(kNoPresetRules);
} // namespace

TEST(no_rules_commands_and_requests_refused) {
    Rig r(noRules());
    CHECK(r.done(r.startCall));
    CHECK(r.machine() != nullptr);
    const CallId load = r.load(header() + "keys:\n  - key: 1\n");
    CHECK_EQ(r.reason(load), kRefusal);
    const CallId step = r.send("run-step", Value::object({{"verb", "expect"}, {"value", "1"}}));
    CHECK_EQ(r.reason(step), kRefusal);
    for (const char* wait : {"wait-idle", "wait-finished"}) CHECK_EQ(r.reason(r.send(wait)), kRefusal);
    const auto check = r.ask("check-preset", Value::object({{"ref", r.write(header())}}));
    CHECK(!check.done);
    CHECK_EQ(check.reason, kRefusal);
    CHECK(!r.session->busy());
    CHECK(r.appLog.has(calcu::applog::AppLogLevel::Warn, "No preset rules"));
}
