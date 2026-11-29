// Golden runs of the PC-1403H, replayed through the machine interface. A
// run that differs is a finding, not a new reference.
//
// Each tests/golden-runs/<name>.run is a script; <name>.golden is what the
// machine did. CALCU1403_GOLDEN_RECORD=<folder> writes the recording of
// every script into that folder (a draft beside the references; it never
// writes into tests/golden-runs/).
//
// Script lines (# starts a comment):
//   model <id>          the model of the BuildRequest
//   boot                build(), coldBoot(), on to key readiness
//   keys <id> ...       each key pressed and released, 0.1 s each
//   run <seconds>       advance(tick rate × seconds)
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

#include "Machine/Catalogue1403.hpp"
#include "Machine/Pc1403Machine.hpp"
#include "Product1403.hpp"
#include "TestHarness.hpp"

using namespace calcu::machine;

namespace {

namespace fs = std::filesystem;

std::string readText(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

struct Run {
    calcu::roms::LookupResult roms = c1403::lookUpRoms("roms");
    calcu::harness::GlyphFont font = c1403::displayFont(roms.set.get());
    std::string model;
    std::unique_ptr<Machine> m;
    std::string out, error;

    Ticks tenth() const { return m->descriptor().tickRate / 10; }

    void boot() {
        c1403::Builder1403 builder;
        BuildRequest req;
        req.model = ModelId{model};
        const MachineDescriptor* d = c1403::catalogue().model(req.model);
        if (!d) { error = "unknown model " + model; return; }
        req.roms = roms.set->imagesFor(*d, std::nullopt);
        BuildResult built = build(c1403::catalogue(), builder, req);
        if (!built.machine) { error = built.refusal; return; }
        m = std::move(built.machine);
        m->coldBoot();
        // The ROM's start takes well under a second; 5 s is the readiness bound of the product.
        for (int i = 0; i < 50 && !m->isKeyReady(); ++i) m->advance(tenth());
        if (!m->isKeyReady()) error = "no key readiness after the cold boot";
    }

    void record(const std::string& line) {
        out += "> " + line + "\n";
        const DisplayOutput o = m->readDisplay();
        auto t = calcu::harness::readDotMatrix(std::get<DotMatrixFrame>(o.frame), font, o.indicators,
                                               m->descriptor().display.indicators);
        out += "  cycles " + std::to_string(m->tickCount()) + "\n";
        if (!o.on) out += "  lcd (off)\n";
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
        if (cmd == "boot") { boot(); if (error.empty()) record(line); return; }
        if (!m) { error = "boot first"; return; }
        if (cmd == "keys") {
            std::string k;
            while (in >> k) {
                m->keyDown(KeyId{k});
                m->advance(tenth());
                m->keyUp(KeyId{k});
                m->advance(tenth());
            }
        } else if (cmd == "run") {
            double s = 0;
            in >> s;
            m->advance(static_cast<Ticks>(static_cast<double>(m->descriptor().tickRate) * s));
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
    SKIP_UNLESS(c1403::lookUpRoms("roms").ok(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    const fs::path dir = "tests/golden-runs";
    const char* draft = std::getenv("CALCU1403_GOLDEN_RECORD");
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
