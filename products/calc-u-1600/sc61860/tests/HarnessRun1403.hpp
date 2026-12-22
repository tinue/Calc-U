#pragma once
// The harness on the product, as the tests drive it: a server of its own
// per test, its replies as text; started with the PC-1403H, as
// `--product c1403` does, unless the options name a model or settings.
#include <initializer_list>
#include <memory>
#include <string>

#include "Machine/Models1403.hpp"
#include "TestHarness.hpp"
#include "app/HarnessProduct.hpp"
#include "harness/Run.hpp"

namespace c1403::test {

struct Run {
    std::unique_ptr<calcu::harness::HarnessProduct> product = cu1600::makeHarnessProduct();
    std::unique_ptr<calcu::harness::Server> server;
    std::string error;
    explicit Run(calcu::harness::RunOptions o = {}) {
        if (!o.startModel) o.startModel = calcu::machine::ModelId{kPc1403H};
        server = calcu::harness::Server::start(*product, o, &error);
    }
    ~Run() {
        if (server) server->finish();
    }
    std::string line(const std::string& l) { return server->line(l).text; }
    bool done(const std::string& l) { return line(l).starts_with("done"); }
};

inline bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// The server on `model`, the PC-1360 with a fresh 32 KB RAM card in slot 1
// (it shows only `*` without one); false (a failed check) when it did not start.
inline bool started(Run& r, const std::string& model) {
    CHECK(r.server != nullptr);
    if (!r.server) return false;
    CHECK_EQ(r.line("model " + model), std::string("done\n"));
    if (model == kPc1360) CHECK_EQ(r.line("attach slot-1 RAM-32K"), std::string("done\n"));
    return true;
}

// The same, cold-booted.
inline bool coldBooted(Run& r, const std::string& model) {
    if (!started(r, model)) return false;
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    return true;
}

// `model` cold-booted and ready for a command: board B's MEMORY ALL CLEAR
// answered, the PC-1360's RAM CARD S1 CLEAR O.K. ? too, the PC-1401's cold
// start over (it asks nothing).
inline bool ready(Run& r, const std::string& model) {
    if (!coldBooted(r, model)) return false;
    CHECK(r.done("wait"));
    const Model1403::Board board = modelOf(model)->board;
    if (board != Model1403::Board::Pc1401) {
        CHECK(r.done(board == Model1403::Board::Pc1360 ? "key y" : "key enter"));
        CHECK(r.done("wait"));
    }
    return true;
}

// `key` (BASIC; the PC-1360's MODE) pressed until the display shows `m`
// (CAL, RUN, PRO in turn).
inline bool mode(Run& r, const char* m, const char* key = "basic") {
    for (int i = 0; i < 3 && !has(r.line("display-text"), m); ++i) {
        r.line(std::string("key ") + key);
        r.line("wait");
    }
    return has(r.line("display-text"), m);
}

// Each line typed with a wait after it while the ROM stores it (PRO mode).
inline void typeLines(Run& r, std::initializer_list<const char*> lines) {
    for (const char* l : lines) {
        CHECK(r.done(std::string("type ") + l));
        CHECK(r.done("wait 0.4s"));
    }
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
