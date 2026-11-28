// The real PC-1403H ROM: a cold boot reaches MEMORY ALL CLEAR O.K.?, ENTER
// answers it; the trace of the first instructions is written for the trace
// reader's test (build/trace-test.bin). Skipped without roms/.

#include <cstdio>
#include <fstream>
#include <memory>
#include <string>

#include "Machine/Catalogue1403.hpp"
#include "Machine/Pc1403Machine.hpp"
#include "Machine/TraceRecords.hpp"
#include "Product1403.hpp"
#include "TestHarness.hpp"

using namespace calcu::machine;

namespace {

struct Booted {
    calcu::roms::LookupResult roms = c1403::lookUpRoms("roms");
    calcu::harness::GlyphFont font = c1403::displayFont(roms.set.get());
    std::unique_ptr<Machine> machine;

    bool build() {
        if (!roms.ok()) return false;
        c1403::Builder1403 builder;
        BuildRequest req;
        req.model = ModelId{c1403::kPc1403H};
        const MachineDescriptor* d = c1403::catalogue().model(req.model);
        req.roms = roms.set->imagesFor(*d, std::nullopt);
        machine = calcu::machine::build(c1403::catalogue(), builder, req).machine;
        return machine != nullptr;
    }
    calcu::harness::DisplayText read() {
        const DisplayOutput o = machine->readDisplay();
        auto t = calcu::harness::readDotMatrix(std::get<DotMatrixFrame>(o.frame), font, o.indicators,
                                               machine->descriptor().display.indicators);
        t.on = o.on;
        return t;
    }
    std::string text() {
        const auto t = read();
        return t.on && !t.rows.empty() ? t.rows[0] : std::string("(display off)");
    }
    std::string indicators() {
        std::string s;
        for (const auto& [name, brightness] : read().indicators) s += (s.empty() ? "" : " ") + name;
        return s;
    }
    // Runs until the display shows `want`, at most `seconds`.
    bool runUntil(const std::string& want, double seconds) {
        const Ticks step = machine->descriptor().tickRate / 10;
        for (double s = 0; s < seconds; s += 0.1) {
            machine->advance(step);
            if (text().find(want) != std::string::npos) return true;
        }
        return false;
    }
    void press(const char* key) {
        const Ticks t = machine->descriptor().tickRate / 10;
        machine->keyDown(KeyId{key});
        machine->advance(t);
        machine->keyUp(KeyId{key});
        machine->advance(t);
    }
};

} // namespace

// Both displays as a real PC-1403H shows them after an ALL RESET (checked on
// the maintainer's machine, 2026-11-28).
TEST(pc1403h_cold_boot_asks_memory_all_clear) {
    Booted b;
    SKIP_UNLESS(b.build(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    b.machine->coldBoot();
    CHECK(b.runUntil("MEMORY ALL CLEAR O.K.?", 5.0));
    CHECK_EQ(b.text(), std::string(" MEMORY ALL CLEAR O.K.?"));
    CHECK_EQ(b.indicators(), std::string("BUSY"));
    CHECK(b.machine->isKeyReady());
    b.press("enter");
    CHECK(b.runUntil("0.", 3.0));
    CHECK_EQ(b.text(), std::string("                  0."));
    CHECK_EQ(b.indicators(), std::string("CAL G DE"));
    CHECK(b.machine->isKeyReady());
}

TEST(pc1403h_trace_of_the_cold_start) {
    Booted b;
    SKIP_UNLESS(b.build(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    auto* records = first<c1403::TraceRecords>(*b.machine);
    CHECK(records != nullptr);
    std::vector<std::uint8_t> out;
    CHECK(records->begin(out));
    b.machine->coldBoot();
    b.machine->advance(20'000);
    records->take(out, ~0ull);
    records->end(out);
    CHECK(out.size() > 6 + 5 + c1403::kInstructionRecordBytes);
    CHECK_EQ(out[0], 'S');
    CHECK_EQ(out[4], c1403::kTraceVersion);
    // The first instruction is at 0000 (the reset: WAIT E0).
    const std::size_t first = 4 + 1 + 1 + 4;
    CHECK_EQ(out[first], c1403::kRecordInstruction);
    CHECK_EQ(out[first + 9], 0x00);
    CHECK_EQ(out[first + 10], 0x00);
    CHECK_EQ(out[first + 12], 0x4E);
    std::ofstream("build/trace-test.bin", std::ios::binary)
        .write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
}
