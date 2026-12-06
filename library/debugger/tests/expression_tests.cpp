// The debugger's expressions (Expression.hpp): every operator, names,
// memory in both spaces and byte orders, and the errors, in contexts with
// and without names and memory.

#include <cstdint>
#include <cstdio>
#include <map>
#include <string>

#include "TestHarness.hpp"
#include "debugger/Expression.hpp"

namespace {

// ── Expressions ───────────────────────────────────────────────────────────

calcu::debugger::ExpressionResult eval(const std::string& text, bool bigEndian = false) {
    static std::map<std::string, int64_t> names = {{"a", 0x10}, {"hl", 0x7A00}, {"cf", 1}, {"LOOP", 0x40C5}};
    static uint8_t mem[65536] = {};
    mem[0x7A00] = 0x34; mem[0x7A01] = 0x12;
    calcu::debugger::ExpressionContext ctx;
    ctx.lookup = [](const std::string& n, int64_t* v) {
        auto it = names.find(n);
        if (it == names.end()) return false;
        *v = it->second;
        return true;
    };
    ctx.readByte = [](uint16_t addr, bool me1, uint8_t* v) {
        if (me1) return false;
        *v = mem[addr];
        return true;
    };
    ctx.bigEndian = bigEndian;
    return calcu::debugger::evaluate(text, ctx);
}

bool evalIs(const std::string& text, int64_t want, bool bigEndian = false) {
    calcu::debugger::ExpressionResult r = eval(text, bigEndian);
    if (!r.ok || r.value != want)
        std::fprintf(stderr, "  expr \"%s\": ok=%d value=%lld error=%s\n", text.c_str(), r.ok, (long long)r.value, r.error.c_str());
    return r.ok && r.value == want;
}

TEST(expressions_evaluate) {
    CHECK(evalIs("A == 0x10", 1));
    CHECK(evalIs("a != 16", 0));
    CHECK(evalIs("1 + 2 * 3", 7));
    CHECK(evalIs("(1 + 2) * 3", 9));
    CHECK(evalIs("$FF & &0F | 0x100", 0x10F));
    CHECK(evalIs("1 << 4 >> 2", 4));
    CHECK(evalIs("-a + 20", 4));
    CHECK(evalIs("!cf || a >= 0x10 && a < 0x20", 1));
    CHECK(evalIs("~0 & 0xFF", 0xFF));
    CHECK(evalIs("[hl]", 0x34));
    CHECK(evalIs("w[hl]", 0x1234));
    CHECK(evalIs("w[hl]", 0x3412, /*bigEndian=*/true));
    CHECK(evalIs("[0x7A00 + 1] == 0x12", 1));
    CHECK(evalIs("LOOP", 0x40C5));
    CHECK(evalIs("10 % 4 + 9 / 2", 6));
    CHECK(!eval("nosuch + 1").ok);
    CHECK(!eval("#[0]").ok);      // unreadable
    CHECK(!eval("1 +").ok);
    CHECK(!eval("(1").ok);
    CHECK(!eval("1 / 0").ok);
    CHECK(!eval("").ok);
    CHECK(eval("nosuch").error.find("nosuch") != std::string::npos);
}

TEST(expressions_evaluate_as_written) {
    static std::map<std::string, int64_t> names = {{"a", 0x10}, {"hl", 0x7A00}, {"cf", 1}, {"LOOP", 0x40C5}, {"Mixed", 7}};
    static uint8_t mem[65536] = {};
    mem[0x7A00] = 0x34; mem[0x7A01] = 0x12; mem[0x0010] = 0x99;
    calcu::debugger::ExpressionContext full;
    full.lookup = [](const std::string& n, int64_t* v) {
        auto it = names.find(n);
        if (it == names.end()) return false;
        *v = it->second;
        return true;
    };
    full.readByte = [](uint16_t addr, bool me1, uint8_t* v) {
        if (addr == 0x1234 || (me1 && addr >= 0x8000)) return false;
        *v = mem[addr];
        return true;
    };
    calcu::debugger::ExpressionContext bigEndian = full;
    bigEndian.bigEndian = true;
    calcu::debugger::ExpressionContext noMemory = full;
    noMemory.readByte = nullptr;
    calcu::debugger::ExpressionContext nothing;
    enum Context { Full, BigEndian, NoMemory, Nothing };
    const calcu::debugger::ExpressionContext* contexts[] = {&full, &bigEndian, &noMemory, &nothing};

    struct Case {
        Context context;
        const char* text;
        bool ok;
        int64_t value;
        const char* error;
    };
    // Every text in the full context; in the others only where the answer
    // differs from the full one (the rest is checked there too).
    const Case cases[] = {
        {Full, "", false, 0, "empty expression"},
        {Full, "  ", false, 0, "empty expression"},
        {Full, "1", true, 1, ""},
        {Full, "0x10", true, 0x10, ""},
        {Full, "$ff", true, 0xFF, ""},
        {Full, "&7A00", true, 0x7A00, ""},
        {Full, "0x", false, 0, "missing hex digits"},
        {Full, "$", false, 0, "missing hex digits"},
        {Full, "12+3*4", true, 0x18, ""},
        {Full, "(1+2)*3", true, 9, ""},
        {Full, "-5 % 3", true, -2, ""},
        {Full, "~0", true, -1, ""},
        {Full, "!0", true, 1, ""},
        {Full, "!!7", true, 1, ""},
        {Full, "+3", true, 3, ""},
        {Full, "1<<4", true, 0x10, ""},
        {Full, "256>>2", true, 0x40, ""},
        {Full, "1<2", true, 1, ""},
        {Full, "2<=2", true, 1, ""},
        {Full, "3>2", true, 1, ""},
        {Full, "3>=4", true, 0, ""},
        {Full, "1==1", true, 1, ""},
        {Full, "1!=1", true, 0, ""},
        {Full, "6&3", true, 2, ""},
        {Full, "6|3", true, 7, ""},
        {Full, "6^3", true, 5, ""},
        {Full, "1&&0", true, 0, ""},
        {Full, "0||2", true, 1, ""},
        {Full, "a", true, 0x10, ""},
        {Full, "A", true, 0x10, ""},
        {Full, "hl", true, 0x7A00, ""},
        {Full, "Mixed", true, 7, ""},
        {Full, "mixed", false, 0, "unknown name 'mixed'"},
        {Full, "LOOP", true, 0x40C5, ""},
        {Full, "loop", false, 0, "unknown name 'loop'"},
        {Full, "foo", false, 0, "unknown name 'foo'"},
        {Full, "foo +", false, 0, "unknown name 'foo'"},
        {Full, "foo bar", false, 0, "unknown name 'foo'"},
        {Full, "a b", false, 0, "unexpected 'b'"},
        {Full, "1 2", false, 0, "unexpected '2'"},
        {Full, "1/0", false, 0, "division by zero"},
        {Full, "1/0*", false, 0, "division by zero"},
        {Full, "1%0", false, 0, "division by zero"},
        {Full, "1/foo", false, 0, "unknown name 'foo'"},
        {Full, "foo/0", false, 0, "unknown name 'foo'"},
        {Full, "[hl]", true, 0x34, ""},
        {Full, "w[hl]", true, 0x1234, ""},
        {Full, "#[0x10]", true, 0x99, ""},
        {Full, "#[0x9000]", false, 0, "memory at 36864 is not readable"},
        {Full, "[0x1234]", false, 0, "memory at 4660 is not readable"},
        {Full, "w[0x1233]", false, 0, "memory at 4659 is not readable"},
        {Full, "[hl", false, 0, "missing ']'"},
        {Full, "w[", false, 0, "unexpected end of expression"},
        {Full, "#[", false, 0, "unexpected end of expression"},
        {Full, "(1+2", false, 0, "missing ')'"},
        {Full, "1+2)", false, 0, "unexpected ')'"},
        {Full, "1+", false, 0, "unexpected end of expression"},
        {Full, "*2", false, 0, "unexpected '*'"},
        {Full, "!=3", false, 0, "unexpected '!'"},
        {Full, "a == 0x10 && cf", true, 1, ""},
        {Full, "[hl] == 0x34 || foo", false, 0, "unknown name 'foo'"},
        {Full, "(foo", false, 0, "unknown name 'foo'"},
        {Full, "[foo]", false, 0, "unknown name 'foo'"},
        {Full, "[1/0]", false, 0, "division by zero"},
        {Full, "1 + [0x1234] + foo", false, 0, "memory at 4660 is not readable"},
        {Full, "foo + [0x1234]", false, 0, "unknown name 'foo'"},
        {Full, "0x7FFFFFFFFFFFFFFF+1", true, INT64_MIN, ""},
        {Full, "-(-9223372036854775807-1)", true, INT64_MIN, ""},
        {Full, "(-9223372036854775807-1)/-1", true, INT64_MIN, ""},
        {Full, "(-9223372036854775807-1)%-1", true, 0, ""},
        {Full, "0x7FFFFFFFFFFFFFFF*2", true, -2, ""},
        {Full, "1<<64", true, 1, ""},
        {Full, "1<<63", true, INT64_MIN, ""},
        {Full, "-1>>1", true, -1, ""},
        {Full, "a&&&cf", true, 1, ""},
        {Full, "a|||cf", false, 0, "unexpected '|'"},
        {Full, "a<<<1", false, 0, "unexpected '<'"},
        {Full, "a===1", false, 0, "unexpected '='"},
        {Full, "_x.y$'", false, 0, "unknown name '_x.y$''"},
        {Full, "w [hl]", false, 0, "unknown name 'w'"},
        {Full, "W[hl]", true, 0x1234, ""},
        {Full, "#(1)", false, 0, "unexpected '#'"},
        {Full, "((((((1))))))", true, 1, ""},
        {Full, "1 ? 2", false, 0, "unexpected '?'"},
        {Full, "@", false, 0, "unexpected '@'"},
        {Full, "a @", false, 0, "unexpected '@'"},
        {Full, "[hl] @", false, 0, "unexpected '@'"},
        {Full, "1 +\t2", true, 3, ""},
        {BigEndian, "w[hl]", true, 0x3412, ""},
        {BigEndian, "W[hl]", true, 0x3412, ""},
        {NoMemory, "[hl]", false, 0, "memory not available"},
        {NoMemory, "w[hl]", false, 0, "memory not available"},
        {NoMemory, "#[0x10]", false, 0, "memory not available"},
        {NoMemory, "#[0x9000]", false, 0, "memory not available"},
        {NoMemory, "[0x1234]", false, 0, "memory not available"},
        {NoMemory, "w[0x1233]", false, 0, "memory not available"},
        {NoMemory, "[hl] == 0x34 || foo", false, 0, "memory not available"},
        {NoMemory, "1 + [0x1234] + foo", false, 0, "memory not available"},
        {NoMemory, "W[hl]", false, 0, "memory not available"},
        {NoMemory, "[hl] @", false, 0, "memory not available"},
        {Nothing, "a", false, 0, "unknown name 'a'"},
        {Nothing, "A", false, 0, "unknown name 'A'"},
        {Nothing, "hl", false, 0, "unknown name 'hl'"},
        {Nothing, "Mixed", false, 0, "unknown name 'Mixed'"},
        {Nothing, "LOOP", false, 0, "unknown name 'LOOP'"},
        {Nothing, "a b", false, 0, "unknown name 'a'"},
        {Nothing, "[hl]", false, 0, "unknown name 'hl'"},
        {Nothing, "w[hl]", false, 0, "unknown name 'hl'"},
        {Nothing, "#[0x10]", false, 0, "memory not available"},
        {Nothing, "#[0x9000]", false, 0, "memory not available"},
        {Nothing, "[0x1234]", false, 0, "memory not available"},
        {Nothing, "w[0x1233]", false, 0, "memory not available"},
        {Nothing, "[hl", false, 0, "unknown name 'hl'"},
        {Nothing, "a == 0x10 && cf", false, 0, "unknown name 'a'"},
        {Nothing, "[hl] == 0x34 || foo", false, 0, "unknown name 'hl'"},
        {Nothing, "1 + [0x1234] + foo", false, 0, "memory not available"},
        {Nothing, "a&&&cf", false, 0, "unknown name 'a'"},
        {Nothing, "a|||cf", false, 0, "unknown name 'a'"},
        {Nothing, "a<<<1", false, 0, "unknown name 'a'"},
        {Nothing, "a===1", false, 0, "unknown name 'a'"},
        {Nothing, "W[hl]", false, 0, "unknown name 'hl'"},
        {Nothing, "a @", false, 0, "unknown name 'a'"},
        {Nothing, "[hl] @", false, 0, "unknown name 'hl'"},
    };
    int mismatches = 0;
    auto check = [&](Context c, const char* text, bool ok, int64_t value, const std::string& error) {
        const calcu::debugger::ExpressionResult got = calcu::debugger::evaluate(text, *contexts[c]);
        if (got.ok != ok || got.error != error || (ok && got.value != value)) {
            if (mismatches++ < 10)
                std::fprintf(stderr, "  expr \"%s\" in context %d: want ok=%d %lld '%s', got ok=%d %lld '%s'\n", text, int(c),
                             ok, (long long)value, error.c_str(), got.ok, (long long)got.value, got.error.c_str());
        }
    };
    for (const Case& k : cases) check(k.context, k.text, k.ok, k.value, k.error);
    for (const Case& k : cases) {
        if (k.context != Full) continue;
        for (Context c : {BigEndian, NoMemory, Nothing}) {
            bool listed = false;
            for (const Case& other : cases) listed = listed || (other.context == c && std::string(other.text) == k.text);
            if (!listed) check(c, k.text, k.ok, k.value, k.error);
        }
    }
    CHECK(mismatches == 0);
}

} // namespace
