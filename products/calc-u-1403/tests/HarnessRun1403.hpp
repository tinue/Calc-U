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

} // namespace c1403::test
