#pragma once
// The harness on the product, as the tests drive it: a server of its own
// per test, its replies as text; started with the PC-1403H, as
// `--product c1403` does, unless the options name a model or settings.
#include <algorithm>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "Test1403.hpp"
#include "../../tests/harness/HarnessRun.hpp"
#include "Board/Sc61860Keyboard.hpp"
#include "Machine/Models1403.hpp"
#include "TestHarness.hpp"

namespace c1403::test {

struct Run : harnesstest::Run {
    explicit Run(calcu::harness::RunOptions o = {}) : harnesstest::Run(onPc1403H(std::move(o))) {}
    bool done(const std::string& l) { return line(l).starts_with("done"); }

private:
    static calcu::harness::RunOptions onPc1403H(calcu::harness::RunOptions o) {
        if (!o.startModel) o.startModel = calcu::machine::ModelId{kPc1403H};
        return o;
    }
};

using harnesstest::has;

// The server on `model`, one with card slots with a fresh RAM card in slot 1
// (largestCard); false (a failed check) when it did not start.
inline bool started(Run& r, const std::string& model) {
    CHECK(r.server != nullptr);
    if (!r.server) return false;
    CHECK_EQ(r.line("model " + model), std::string("done\n"));
    if (modelOf(model)->cardSlots) CHECK_EQ(r.line("attach slot-1 " + largestCard(model)), std::string("done\n"));
    return true;
}

// The same, cold-booted.
inline bool coldBooted(Run& r, const std::string& model) {
    if (!started(r, model)) return false;
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    return true;
}

// `model` cold-booted and ready for a command: board B's MEMORY ALL CLEAR
// answered, the PC-1360's RAM CARD S1 CLEAR O.K. ? too, the PC-1401's,
// PC-1261's and PC-1350's cold start over (they ask nothing).
inline bool ready(Run& r, const std::string& model) {
    if (!coldBooted(r, model)) return false;
    CHECK(r.done("wait"));
    const Model1403::Board board = modelOf(model)->board;
    if (board != Model1403::Board::Pc1401 && board != Model1403::Board::Pc1261 && board != Model1403::Board::Pc1350) {
        CHECK(r.done(board == Model1403::Board::Pc1360 ? "key y" : "key enter"));
        CHECK(r.done("wait"));
    }
    return true;
}

// The model's MODE key, else its BASIC, pressed until the display shows `m`
// (CAL, RUN, PRO in turn).
inline bool mode(Run& r, const char* m) {
    const Model1403* model = r.machine() ? modelOf(r.machine()->descriptor().model.value) : nullptr;
    const auto keys = model ? Sc61860Keyboard::names(*model->keys) : std::vector<std::string>{};
    const std::string key = std::find(keys.begin(), keys.end(), "mode") != keys.end() ? "key mode" : "key basic";
    for (int i = 0; i < 3 && !has(r.line("display-text"), m); ++i) {
        r.line(key);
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
