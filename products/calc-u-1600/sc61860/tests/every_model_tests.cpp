// What every SC61860 model does, on its own ROM: it boots until it takes a
// command and calculates, its ROM tells every key of the matrix apart, and
// every character the typing knows arrives in a program. (The tape and the
// printer: cassette_tests, ce126p_rom_tests; the debugger's attach:
// dap/dap_tests; the faceplate: faceplate_layout_tests.) A new model is in
// the loops by its row in Models1403.cpp.

#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "HarnessRun1403.hpp"
#include "Machine/Pc140xMachine.hpp"
#include "Test1403.hpp"
#include "TestHarness.hpp"
#include "peripherals/Controls.hpp"

using c1403::Model1403;
using c1403::test::forEachModel;
using c1403::test::has;
using c1403::test::mode;
using c1403::test::Run;
using namespace calcu::machine;

TEST(every_model_boots_and_calculates) {
    forEachModel([](const Model1403& m) {
        Run r;
        if (!c1403::test::ready(r, m.id)) return;
        CHECK(mode(r, "RUN"));
        CHECK(r.done("type 7*6"));
        CHECK(r.done("wait"));
        CHECK(has(r.line("display-text"), "42."));
        CHECK(has(r.line("idle-state"), "takes keys: yes"));
    });
}

// The key scan's code (A at the routine's RTN) is another one for each key:
// in RUN mode, since CAL puts its own table's entry in its place.
TEST(every_model_tells_its_keys_apart) {
    forEachModel([](const Model1403& m) {
        const auto machine = c1403::test::buildMachine(c1403::test::roms(), m.id);
        CHECK(machine != nullptr);
        if (!machine) return;
        machine->coldBoot();
        const TickRate second = machine->descriptor().tickRate;
        machine->advance(5 * second);
        const auto press = [&](const char* key) {
            machine->keyDown(KeyId{key});
            machine->advance(second / 5);
            machine->keyUp(KeyId{key});
            machine->advance(second);
        };
        const std::set<std::string> keys = c1403::test::coreKeys(*m.keys);
        const char* const leavesCal = keys.count("cal") ? "basic" : nullptr;
        if (m.coldStartAnswer) press(m.coldStartAnswer);
        if (leavesCal) press(leavesCal);
        const auto& cpu = static_cast<c1403::Pc140xMachine&>(*machine).board().cpu();
        const auto runTo = [&](std::uint16_t pc) {
            for (TickRate i = 0; i < second && cpu.pc() != pc; ++i) machine->advance(1);
            return cpu.pc() == pc;
        };
        std::map<int, std::string> codes;
        for (const auto& key : m.keys->keys) {
            const std::string name = key.name;
            machine->keyDown(KeyId{name});
            const bool scanned = runTo(m.keyScan) && runTo(m.keyScanReturn);
            CHECK(scanned);
            const auto [it, first] = codes.emplace(cpu.ram(c1403::Sc61860::kA), name);
            if (scanned && !first) CHECK_EQ(name + " and " + it->second, std::string("two codes"));
            machine->keyUp(KeyId{name});
            machine->advance(second / 5);
            if (leavesCal && name == "cal") press(leavesCal);
        }
    });
}

TEST(every_model_stores_the_typed_characters) {
    forEachModel([](const Model1403& m) {
        const c1403::Typing1403 typing;
        const calcu::typing::TypingProfile* profile = typing.profile(ModelId{m.id});
        CHECK(profile != nullptr);
        if (!profile) return;
        std::vector<std::string> lines;
        for (char32_t c = U' ' + 1; c <= U'~'; ++c) {
            if (c == U'"' || (c >= U'a' && c <= U'z') || !profile->charKeys(c, nullptr)) continue;
            if (lines.empty() || lines.back().size() >= 24)
                lines.push_back(std::to_string(10 * (lines.size() + 1)) + " PRINT \"");
            lines.back() += static_cast<char>(c);
        }
        CHECK(lines.size() >= 3);   // the letters and digits alone fill two
        Run r;
        if (!c1403::test::ready(r, m.id)) return;
        CHECK(mode(r, "PRO"));
        std::string want = "done " + std::to_string(lines.size()) + "\n";
        for (std::string& l : lines) {
            l += '"';
            c1403::test::typeLines(r, {l.c_str()});
            want += l + "\n";
        }
        CHECK_EQ(r.line("list-basic"), want);
    });
}
