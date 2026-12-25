// Golden runs of every model, replayed through the machine interface. A
// run that differs is a finding, not a new reference.
//
// Each tests/golden-runs/<name>.run is a script; <name>.golden is what the
// machine did. CALCU1600_SC61860_GOLDEN_RECORD=<folder> writes the recording of
// every script into that folder (a draft beside the references; it never
// writes into tests/golden-runs/).
//
// Script lines (# starts a comment):
//   model <id>          the model of the BuildRequest
//   cards <id> ...      the RAM cards from slot 1 on (none given: the largest in slot 1)
//   boot                build(), coldBoot(), on to key readiness
//   keys <id> ...       each key pressed and released, 0.1 s each
//   type <text>         the text's keys by the model's typing profile, then ENTER, 0.1 s each
//   run <seconds>       advance(tick rate × seconds)
//   switch <id> <position>  one of the machine's own switches (POWER: `power` on|off) or slides
// After every line the run records the tick count, the display as text
// and its indicators, and whether the machine takes a key.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "peripherals/Controls.hpp"
#include "testing/Files.hpp"

using namespace calcu::machine;

namespace {

namespace fs = std::filesystem;

using calcu::testing::readText;

struct Run {
    calcu::roms::LookupResult roms = c1403::test::roms();
    c1403::DisplayFont1403 font = c1403::displayFont(roms.set.get());
    std::string model;
    std::unique_ptr<Machine> m;
    std::vector<std::string> cards;
    std::string out, error;

    Ticks tenth() const { return m->descriptor().tickRate / 10; }

    void press(const KeyId& k) {
        m->keyDown(k);
        m->advance(tenth());
        m->keyUp(k);
        m->advance(tenth());
    }

    void boot() {
        m = c1403::test::buildMachine(roms, model, &error, 0, {}, cards);
        if (!m) return;
        m->coldBoot();
        // The ROM's start takes well under a second; 5 s is the readiness bound of the product.
        for (int i = 0; i < 50 && !m->isKeyReady(); ++i) m->advance(tenth());
        if (!m->isKeyReady()) error = "no key readiness after the cold boot";
    }

    void record(const std::string& line) {
        out += "> " + line + "\n";
        const auto t = *c1403::readDisplay(m->readDisplay(), font, m->descriptor());
        out += "  cycles " + std::to_string(m->tickCount()) + "\n";
        if (!t.on) out += "  lcd (off)\n";
        else
            for (const auto& r : t.rows) out += "  lcd |" + r + "|\n";
        out += "  indicators";
        for (const auto& [name, brightness] : t.indicators) out += " " + name;
        out += "\n  key-ready " + std::string(m->isKeyReady() ? "yes" : "no") + "\n";
    }

    void command(const std::string& line) {
        std::istringstream in(line);
        std::string cmd;
        in >> cmd;
        if (cmd == "model") { in >> model; return; }
        if (cmd == "cards") {
            for (std::string c; in >> c;) cards.push_back(c);
            return;
        }
        if (cmd == "boot") { boot(); if (error.empty()) record(line); return; }
        if (!m) { error = "boot first"; return; }
        if (cmd == "keys") {
            std::string k;
            while (in >> k) press(KeyId{k});
        } else if (cmd == "type") {
            static const c1403::Typing1403 typing;
            const calcu::typing::TypingProfile& profile = *typing.profile(ModelId{model});
            std::string text;
            std::getline(in >> std::ws, text);
            for (const char c : text) {
                const auto presses = profile.charKeys(static_cast<char32_t>(c), nullptr);
                if (!presses) { error = std::string("no key for ") + c; return; }
                for (const auto& p : *presses) press(p.key);
            }
            press(*profile.enter);
        } else if (cmd == "run") {
            double s = 0;
            in >> s;
            m->advance(static_cast<Ticks>(static_cast<double>(m->descriptor().tickRate) * s));
        } else if (cmd == "switch") {
            std::string id, position;
            in >> id >> position;
            calcu::peripherals::Controls* c = calcu::peripherals::machineControl(*m, id);
            if (!c || c->move(ControlId{id}, position) != calcu::peripherals::ControlCall::Done) {
                error = "no switch " + id + " " + position;
                return;
            }
        } else { error = "unknown command " + cmd; return; }
        record(line);
    }
};

std::string play(const std::string& script, std::string* error) {
    Run run;
    std::istringstream in(script);
    std::string line;
    while (std::getline(in, line)) {
        if (auto h = line.find(" #"); h != std::string::npos) line.erase(h);
        if (!line.empty() && line[0] == '#') continue;
        while (!line.empty() && (line.back() == ' ' || line.back() == '\r')) line.pop_back();
        if (line.empty()) continue;
        run.command(line);
        if (!run.error.empty()) { *error = run.error; return {}; }
    }
    return run.out;
}

} // namespace

TEST(golden_runs_through_the_interface) {
    SKIP_UNLESS(c1403::test::romsPresent(), c1403::test::kNoRoms);
    const fs::path dir = "sc61860/tests/golden-runs";
    const char* draft = std::getenv("CALCU1600_SC61860_GOLDEN_RECORD");
    if (draft) fs::create_directories(draft);
    std::vector<fs::path> scripts;
    for (const auto& e : fs::directory_iterator(dir))
        if (e.path().extension() == ".run") scripts.push_back(e.path());
    std::sort(scripts.begin(), scripts.end());
    CHECK(!scripts.empty());
    for (const auto& s : scripts) {
        std::string error;
        const std::string got = play(readText(s), &error);
        if (!error.empty()) { std::fprintf(stderr, "FAIL %s: %s\n", s.filename().string().c_str(), error.c_str()); CHECK(false); continue; }
        fs::path golden = s;
        golden.replace_extension(".golden");
        if (draft) std::ofstream(fs::path(draft) / golden.filename(), std::ios::binary) << got;
        if (!fs::exists(golden)) { std::fprintf(stderr, "FAIL %s: no .golden\n", s.filename().string().c_str()); CHECK(false); continue; }
        const std::string want = readText(golden);
        if (got != want) {
            std::istringstream a(want), b(got);
            std::string la, lb;
            for (size_t n = 1;; ++n) {
                const bool ea = !std::getline(a, la), eb = !std::getline(b, lb);
                if (ea && eb) break;
                if (ea || eb || la != lb) {
                    std::fprintf(stderr, "  %s:%zu differs\n    golden: %s\n    run:    %s\n",
                                 golden.filename().string().c_str(), n, la.c_str(), lb.c_str());
                    break;
                }
            }
            CHECK(false);
        }
    }
}
