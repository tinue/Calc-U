#pragma once
// The harness on the product, as the tests drive it: a server of its own
// per test, its replies as text.
#include <memory>
#include <string>

#include "HarnessProduct.hpp"
#include "TestHarness.hpp"
#include "harness/Run.hpp"

namespace c1403::test {

struct Run {
    std::unique_ptr<calcu::harness::HarnessProduct> product = c1403::makeHarnessProduct();
    std::unique_ptr<calcu::harness::Server> server;
    std::string error;
    Run() { server = calcu::harness::Server::start(*product, {}, &error); }
    ~Run() {
        if (server) server->finish();
    }
    std::string line(const std::string& l) { return server->line(l).text; }
    bool done(const std::string& l) { return line(l).starts_with("done"); }
};

inline bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// The server on `model`; false (a failed check) when it did not start.
inline bool started(Run& r, const std::string& model) {
    CHECK(r.server != nullptr);
    if (!r.server) return false;
    CHECK_EQ(r.line("model " + model), std::string("done\n"));
    return true;
}

// The same, cold-booted.
inline bool coldBooted(Run& r, const std::string& model) {
    if (!started(r, model)) return false;
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    return true;
}

// The PC-1403H cold-booted, its MEMORY ALL CLEAR answered.
inline bool memoryCleared(Run& r) {
    if (!coldBooted(r, "PC-1403H")) return false;
    r.line("wait");
    r.line("key enter");
    r.line("wait");
    return true;
}

// Pressed until the display shows `m` (CAL, RUN, PRO in turn).
inline bool mode(Run& r, const char* m) {
    for (int i = 0; i < 3 && !has(r.line("display-text"), m); ++i) {
        r.line("key basic");
        r.line("wait");
    }
    return has(r.line("display-text"), m);
}

// A direct command and the display it leaves; an error shown is cleared
// (C·CE) after it is read, so the next command is typed whole.
inline std::string command(Run& r, const std::string& text) {
    r.line("type " + text);
    r.line("key enter");
    r.line("wait");
    const std::string shown = r.line("display-text");
    if (has(shown, "ERROR")) {
        r.line("key cce");
        r.line("wait");
    }
    return shown;
}

} // namespace c1403::test
