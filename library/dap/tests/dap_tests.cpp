// The DAP's own pieces without a machine: its JSON, the wire's framing,
// hit conditions and log messages.

#include <cstdint>
#include <cstdio>
#include <string>

#include "TestHarness.hpp"
#include "dap/DapBreakpoints.hpp"
#include "dap/DapJson.hpp"
#include "dap/DapWire.hpp"
#include "debugger/Expression.hpp"

namespace {

using calcu::sessions::Value;

TEST(dap_json_round_trip) {
    const std::string text = R"({"seq":3,"type":"request","arguments":{"n":-12,"x":1.5,"b":true,"z":null,"a":[1,"t\n\"é"]}})";
    const auto v = calcu::dap::parseJson(text);
    CHECK(v.has_value());
    CHECK_EQ(calcu::dap::intOf(*v, "seq"), 3);
    const Value* args = v->find("arguments");
    CHECK(args && calcu::dap::intOf(*args, "n") == -12 && calcu::dap::boolOf(*args, "b"));
    CHECK(args && args->find("x") && args->find("x")->real() && *args->find("x")->real() == 1.5);
    CHECK_EQ(calcu::dap::writeJson(*v), text);
    CHECK(!calcu::dap::parseJson("{\"a\":}"));
    CHECK(!calcu::dap::parseJson("[1,2"));
    CHECK_EQ(calcu::dap::unbase64(calcu::dap::base64("\x01\xFFmemory")), std::string("\x01\xFFmemory"));
}

TEST(dap_wire_frames_across_reads) {
    calcu::dap::DapReader r;
    const std::string two = calcu::dap::frame("{\"a\":1}") + "X-Garbage: 1\r\n\r\n" + calcu::dap::frame("{\"b\":2}");
    for (char c : two) r.feed(std::string(1, c));   // a byte at a time
    CHECK_EQ(r.next().value_or(""), std::string("{\"a\":1}"));
    CHECK_EQ(r.next().value_or(""), std::string("{\"b\":2}"));
    CHECK(!r.next());
}

// ── Listening, second client, status ─────────────────────────────────────

TEST(hit_condition_parsing) {
    using calcu::dap::hitConditionMet;
    CHECK(hitConditionMet("3", 3) && !hitConditionMet("3", 4));
    CHECK(hitConditionMet(">= 5", 5) && !hitConditionMet(">=5", 4));
    CHECK(hitConditionMet("% 3", 6) && !hitConditionMet("%3", 7));
    CHECK(hitConditionMet("< 2", 1) && !hitConditionMet("<2", 2));
    bool valid = true;
    CHECK(hitConditionMet("often", 1, &valid) && !valid);
}

TEST(hit_conditions_and_log_templates) {
    struct Hit {
        const char* condition;
        bool valid;
        uint32_t stopsAt; // bit n: the condition is met at hit count n (0..20)
    };
    const Hit hits[] = {
        {"", true, 0x1FFFFF},
        {"  ", true, 0x1FFFFF},
        {"5", true, 0x000020},
        {"== 5", true, 0x000020},
        {"=5", true, 0x000020},
        {">= 3", true, 0x1FFFF8},
        {"<=2", true, 0x000007},
        {"!= 4", true, 0x1FFFEF},
        {"> 1", true, 0x1FFFFC},
        {"<3", true, 0x000007},
        {"% 3", true, 0x049249},
        {"%0", true, 0x000000},
        {"% -2", true, 0x000000},
        {"0x10", true, 0x010000},
        {">= 0x2", true, 0x1FFFFC},
        {"abc", false, 0x1FFFFF},
        {"5x", false, 0x1FFFFF},
        {"==", false, 0x1FFFFF},
        {" % ", false, 0x1FFFFF},
        {"-1", true, 0x000000},
        {"= 3 ", true, 0x000008},
    };
    int mismatches = 0;
    for (const Hit& h : hits)
        for (int n = 0; n <= 20; n++) {
            bool valid = false;
            const bool met = calcu::dap::hitConditionMet(h.condition, n, &valid);
            if (met != (((h.stopsAt >> n) & 1) != 0) || valid != h.valid) {
                if (mismatches++ < 5) std::fprintf(stderr, "  hit \"%s\" at %d: got %d/%d\n", h.condition, n, met, valid);
            }
        }
    calcu::debugger::ExpressionContext ctx;
    ctx.lookup = [](const std::string& n, int64_t* v) {
        if (n != "a" && n != "x") return false;
        *v = n == "a" ? 0x42 : 0x1234;
        return true;
    };
    ctx.readByte = [](uint16_t addr, bool, uint8_t* v) { *v = uint8_t(addr); return addr != 7; };
    struct Log {
        const char* message;
        const char* text;
    };
    const Log logs[] = {
        {"", ""},
        {"plain", "plain"},
        {"a={a}", "a=0x42"},
        {"{a}{x}", "0x420x1234"},
        {"x={x} a={a}!", "x=0x1234 a=0x42!"},
        {"{foo}", "{unknown name 'foo'}"},
        {"{[7]}", "{memory at 7 is not readable}"},
        {"{[8]}", "0x08"},
        {"{-1}", "-1"},
        {"{1/0}", "{division by zero}"},
        {"open {a", "open {a"},
        {"}{a}", "}0x42"},
        {"{}", "{empty expression}"},
        {"{{a}}", "{unexpected '{'}}"},
        {"a={a} b={", "a=0x42 b={"},
        {"{ a + 1 }", "0x43"},
    };
    for (const Log& l : logs) {
        const std::string got = calcu::dap::interpolateLog(l.message, ctx);
        if (got != l.text) {
            if (mismatches++ < 10) std::fprintf(stderr, "  log \"%s\": want '%s', got '%s'\n", l.message, l.text, got.c_str());
        }
    }
    CHECK(mismatches == 0);
}

} // namespace
