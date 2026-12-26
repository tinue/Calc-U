// A DAP client over a test transport (bytes in and out, on the test's
// thread), as VS Code is one over a socket: the products' DAP tests drive
// their app session through it, one host call (`Fixture::call()`) at a time.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "TestHarness.hpp"
#include "presets/ProductRules.hpp"
#include "sessions/Json.hpp"
#include "dap/DapPart.hpp"
#include "dap/DapWire.hpp"
#include "debugger/RunControl.hpp"

namespace calcu::dap::test {

struct TestTransport final : DapTransport {
    std::optional<std::uint16_t> listening;
    std::optional<std::string> refuse;   // listen() fails with it
    std::string busy, out;
    int dropped = 0, quits = 0;
    std::optional<std::string> listen(std::uint16_t port, std::string b) override {
        if (refuse) return refuse;
        listening = port;
        busy = std::move(b);
        return std::nullopt;
    }
    void close() override { listening.reset(); }
    void send(std::string bytes) override { out += bytes; }
    void dropClient() override { ++dropped; }
    void quitProgram() override { ++quits; }
};

inline Value obj(std::initializer_list<Value::Member> m) { return Value::object(m); }

// Frame 0 of the stack after a stop: its source object (empty without one),
// line (-1 without a frame) and name.
struct Top {
    Value source = Value(Value::Object{});
    int line = -1;
    std::string name;
};

// The line `n` (from 1) of a document's text.
inline std::string lineOf(const std::string& text, int n) {
    std::size_t at = 0;
    for (int i = 1; i < n; ++i) {
        const std::size_t nl = text.find('\n', at);
        if (nl == std::string::npos) return {};
        at = nl + 1;
    }
    return text.substr(at, text.find('\n', at) - at);
}

// The variables reference of the registers of the first thread's top frame.
inline constexpr int kRegisters = 1000 * 4 + 1;

template <class Fixture>
struct Client {
    Fixture& fx;
    DapPart& part;
    debugger::RunControl& runControl;
    std::string adapterId;
    TestTransport t;
    DapReader reader;
    std::int64_t seq = 1;
    std::vector<Value> events;
    std::map<std::int64_t, Value> responses;
    std::vector<std::string> output;   // the `output` events' text

    Client(Fixture& f, DapPart& p, debugger::RunControl& rc, std::uint16_t runPort, std::string adapter)
        : fx(f), part(p), runControl(rc), adapterId(std::move(adapter)) {
        part.setTransport(&t);
        part.setRunPort(runPort);
    }
    ~Client() { part.setTransport(nullptr); }
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    void connect() { part.take(DapInput{DapInput::Kind::Connected, {}}); }
    void gone() { part.take(DapInput{DapInput::Kind::Disconnected, {}}); }
    std::int64_t send(const std::string& command, Value args = Value(Value::Object{})) {
        const std::int64_t s = seq++;
        const Value msg = obj({{"seq", Value(s)}, {"type", Value("request")}, {"command", Value(command)}, {"arguments", args}});
        part.take(DapInput{DapInput::Kind::Bytes, frame(calcu::sessions::writeJson(msg))});
        return s;
    }
    void pump() {
        reader.feed(t.out);
        t.out.clear();
        while (auto body = reader.next()) {
            auto v = calcu::sessions::parseJson(*body);
            if (!v) continue;
            if (textOf(*v, "type") == "response") {
                responses[intOf(*v, "request_seq")] = *v;
            } else {
                if (textOf(*v, "event") == "output")
                    if (const Value* b = v->find("body")) output.push_back(textOf(*b, "output"));
                events.push_back(*v);
            }
        }
    }
    // The response to `s`, waited for over at most `calls` host calls.
    std::optional<Value> response(std::int64_t s, int calls = 3000) {
        for (int i = 0;; ++i) {
            pump();
            auto it = responses.find(s);
            if (it != responses.end()) {
                Value r = it->second;
                responses.erase(it);
                return r;
            }
            if (i >= calls) return std::nullopt;
            fx.call();
        }
    }
    // The body of a request that succeeded (an empty object otherwise, with a line).
    Value request(const std::string& command, Value args = Value(Value::Object{}), int calls = 3000) {
        const auto r = response(send(command, std::move(args)), calls);
        if (!r || !boolOf(*r, "success")) {
            std::fprintf(stderr, "  %s: %s\n", command.c_str(), r ? textOf(*r, "message").c_str() : "no response");
            return Value(Value::Object{});
        }
        const Value* b = r->find("body");
        return b ? *b : Value(Value::Object{});
    }
    std::string refusal(const std::string& command, Value args = Value(Value::Object{})) {
        const auto r = response(send(command, std::move(args)));
        if (!r) return "(no response)";
        return boolOf(*r, "success") ? std::string() : textOf(*r, "message");
    }
    // A register of the first thread's top frame set, bytes written; the refusal, empty when done.
    std::string setRegister(const std::string& name, const std::string& value) {
        return refusal("setVariable", obj({{"variablesReference", Value(kRegisters)}, {"name", Value(name)}, {"value", Value(value)}}));
    }
    std::string writeMemory(const std::string& at, const std::string& bytes) {
        return refusal("writeMemory", obj({{"memoryReference", Value(at)}, {"data", Value(calcu::sessions::base64(bytes))}}));
    }
    std::optional<Value> event(const std::string& name, int calls = 1200) {
        for (int i = 0;; ++i) {
            pump();
            for (auto it = events.begin(); it != events.end(); ++it)
                if (textOf(*it, "event") == name) {
                    const Value* b = it->find("body");
                    Value body = b ? *b : Value(Value::Object{});
                    events.erase(it);
                    return body;
                }
            if (i >= calls) return std::nullopt;
            fx.call();
        }
    }
    int count(const std::string& name) {
        pump();
        int n = 0;
        for (const Value& e : events) n += textOf(e, "event") == name;
        return n;
    }
    bool said(const std::string& part_) {
        pump();
        for (const auto& o : output)
            if (o.find(part_) != std::string::npos) return true;
        return false;
    }
    void begin() {
        connect();
        request("initialize", obj({{"adapterID", Value(adapterId)}}));
    }
    // The reason of the next stop, or "" without one.
    std::string stopReason() {
        const auto stop = event("stopped");
        return stop ? textOf(*stop, "reason") : std::string();
    }
    // The reason of the stop that `command` (on thread 1) ends with, or "".
    std::string stoppedBy(const std::string& command, Value::Object args = {}) {
        args.push_back({"threadId", Value(1)});
        request(command, Value(std::move(args)));
        return stopReason();
    }
    debugger::RunControl& rc() { return runControl; }
    Top top(int thread = 1) {
        Top tp;
        const Value st = request("stackTrace", obj({{"threadId", Value(thread)}, {"startFrame", Value(0)}, {"levels", Value(1)}}));
        const Value* frames = st.find("stackFrames");
        if (!frames || !frames->elements() || frames->elements()->empty()) return tp;
        const Value& f = frames->elements()->front();
        if (const Value* s = f.find("source")) tp.source = *s;
        tp.line = static_cast<int>(intOf(f, "line", -1));
        tp.name = textOf(f, "name");
        return tp;
    }
};

// After `initialized`, <prefix>/hello tells who answers: the product, its
// version and the preset format, the facts of the harness's `about`
// (docs/DAP.md, Events), so that a client can tell an app too old for it.
template <class Fixture>
void checkHello(Client<Fixture>& c, const std::string& prefix, const std::string& product, const std::string& version) {
    const std::string name = prefix + "/hello";
    c.begin();
    c.pump();
    std::vector<std::string> names;
    for (const Value& e : c.events) names.push_back(textOf(e, "event"));
    const auto at = std::find(names.begin(), names.end(), "initialized");
    CHECK(at != names.end() && at + 1 != names.end() && *(at + 1) == name);
    const std::optional<Value> hello = c.event(name);
    CHECK(hello.has_value());
    if (!hello) return;
    CHECK_EQ(textOf(*hello, "product"), product);
    CHECK_EQ(textOf(*hello, "version"), version);
    CHECK_EQ(textOf(*hello, "dapVersion"), std::string(kDapVersion));
    CHECK_EQ(intOf(*hello, "presetFormat", -1), std::int64_t{presets::kPresetFormat});
    CHECK_EQ(c.count(name), 0);   // once
}

} // namespace calcu::dap::test
