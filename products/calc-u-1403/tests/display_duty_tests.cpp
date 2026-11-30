// The display's duty with the real ROM (PC-1403-Ref PC-140x/PC-140x-Display.md,
// Turning the display on and off): at the prompt the text at full strength
// and BUSY dark; while `5 WAIT 0 / 10 FOR I=1 TO 100 / 20 PRINT I / 30 NEXT I`
// runs, BUSY steady and the number nearly invisible, and through the
// display's glass at 60 frames a second the digits at about 3 % and
// BUSY full; with DIS kept low, BUSY alone; switched off, nothing. And the
// board's rule without a ROM. Skipped without roms/ but for the board's.

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "Board1403/Board1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/Pc1403Machine.hpp"
#include "Product1403.hpp"
#include "TestHarness.hpp"
#include "machine/Machine.hpp"
#include "sessions/Glass.hpp"
#include "typing/TypingEngine.hpp"

using namespace calcu::machine;

namespace {

float indicator(const DisplayOutput& o, std::string_view name) {
    for (const auto& i : o.indicators)
        if (i.name == name) return i.brightness.value_or(-1.0f);
    return -1.0f;
}

// The highest brightness of the dots and of the indicators other than BUSY;
// the lowest of the dots lit since the last reading (2 when none is).
struct Light {
    float dotsMax = 0, dotsMinLit = 2, othersMax = 0;
    int dotsLit = 0;
};
Light light(const DisplayOutput& o) {
    Light l;
    const auto& f = std::get<DotMatrixFrame>(o.frame);
    for (std::size_t i = 0; i < f.brightness.size(); ++i) {
        l.dotsMax = std::max(l.dotsMax, f.brightness[i]);
        if (f.brightness[i] > 0.0f) {
            ++l.dotsLit;
            l.dotsMinLit = std::min(l.dotsMinLit, f.brightness[i]);
        }
    }
    for (const auto& i : o.indicators)
        if (i.name != "BUSY") l.othersMax = std::max(l.othersMax, i.brightness.value_or(0.0f));
    return l;
}

struct Pc {
    calcu::roms::LookupResult roms = c1403::lookUpRoms(calcu::roms::DirectoryBundle("roms"));
    std::unique_ptr<Machine> machine;
    c1403::Typing1403 typing;

    bool build() {
        if (!roms.ok()) return false;
        c1403::Builder1403 builder;
        BuildRequest req;
        req.model = ModelId{c1403::kPc1403H};
        const MachineDescriptor* d = c1403::catalogue().model(req.model);
        req.roms = roms.set->imagesFor(*d, std::nullopt);
        machine = calcu::machine::build(c1403::catalogue(), builder, req).machine;
        if (!machine) return false;
        machine->coldBoot();
        run(1.0);
        return key("enter") && key("basic") && key("basic");   // CAL -> RUN -> PRO
    }
    Ticks seconds(double s) const { return static_cast<Ticks>(static_cast<double>(machine->descriptor().tickRate) * s); }
    void run(double s) { machine->advance(seconds(s)); }

    // What the typing engine has queued, carried out as the machine session does.
    bool drive(calcu::typing::TypingEngine& e, calcu::typing::Token token) {
        const Ticks end = machine->tickCount() + seconds(60);
        const Ticks frame = machine->descriptor().tickRate / 60;
        for (;;) {
            const Ticks now = machine->tickCount();
            if (e.nextDue(now) <= now) e.act(*machine, now, {});
            if (e.idle()) break;
            if (now >= end) return false;
            Ticks piece = std::min(end - now, frame);
            const Ticks due = e.nextDue(now);
            if (due != calcu::sessions::kNever && due > now) piece = std::min(piece, due - now);
            machine->advance(std::max<Ticks>(1, piece));
        }
        run(0.3);
        const auto r = e.takeResult(token);
        return r && r->done;
    }
    bool key(const char* id) {
        calcu::typing::TypingEngine e;
        e.setMachine(machine.get(), typing.profile(machine->model()), nullptr);
        const auto q = e.typeKeys({calcu::typing::Press{KeyId{id}}}, calcu::typing::Origin::Typed);
        return !q.refused && drive(e, q.token);
    }
    bool type(std::string_view line) {
        calcu::typing::TypingEngine e;
        e.setMachine(machine.get(), typing.profile(machine->model()), nullptr);
        const auto q = e.typeText(line, true, true, calcu::typing::Origin::Typed);
        return !q.refused && drive(e, q.token);
    }
    // The display over `s` seconds from now.
    DisplayOutput over(double s) {
        machine->readDisplay();
        run(s);
        return machine->readDisplay();
    }
};

} // namespace

TEST(lcd1403_duty_follows_dis_and_busy_without_a_rom) {
    c1403::Board1403 b(0x8000);
    b.write(0x3000, 0x7F);   // position 1, column 0: all seven dots
    b.write(0x303D, 0x40);   // CAL
    // No cycle has passed: what is lit now. DIS is low (reset): BUSY alone.
    DisplayOutput o = b.readDisplay();
    CHECK(o.on);
    CHECK_EQ(indicator(o, "BUSY"), 1.0f);
    CHECK_EQ(indicator(o, "CAL"), 0.0f);
    CHECK_EQ(std::get<DotMatrixFrame>(o.frame).dots[0], 0);
    b.outC(0x01);   // DIS on
    o = b.readDisplay();
    CHECK_EQ(indicator(o, "BUSY"), 0.0f);
    CHECK_EQ(indicator(o, "CAL"), 1.0f);
    const auto& f = std::get<DotMatrixFrame>(o.frame);
    CHECK_EQ(f.dots[0], 1);
    CHECK_EQ(f.brightness[0], 1.0f);
    CHECK_EQ(f.brightness.size(), f.dots.size());
    b.outC(0x08);   // OFF: nothing, and the panel off
    o = b.readDisplay();
    CHECK(!o.on);
    CHECK_EQ(indicator(o, "BUSY"), 0.0f);
    CHECK_EQ(indicator(o, "CAL"), 0.0f);
}

TEST(pc1403h_duty_at_the_prompt) {
    Pc pc;
    SKIP_UNLESS(pc.build(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    CHECK(pc.key("basic"));   // RUN mode: the prompt, waiting for a key
    const DisplayOutput o = pc.over(0.5);
    const Light l = light(o);
    CHECK(o.on);
    CHECK(l.dotsLit > 0);
    CHECK_EQ(l.dotsMinLit, 1.0f);
    CHECK_EQ(indicator(o, "BUSY"), 0.0f);
    CHECK_EQ(indicator(o, "RUN"), 1.0f);
}

TEST(pc1403h_duty_while_print_runs_with_wait_0) {
    Pc pc;
    SKIP_UNLESS(pc.build(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    for (const char* line : {"5 WAIT 0", "10 FOR I=1 TO 100", "20 PRINT I", "30 NEXT I"}) CHECK(pc.type(line));
    CHECK(pc.key("basic"));   // RUN mode
    CHECK(pc.type("RUN"));
    pc.run(0.5);
    const DisplayOutput o = pc.over(1.0);
    const Light l = light(o);
    CHECK(o.on);
    CHECK(l.dotsLit > 0);      // the number, faintly
    CHECK(l.dotsMax < 0.02f);
    CHECK(indicator(o, "BUSY") > 0.95f);
}

// The session's view: one reading a frame, through the glass of the
// display's descriptor. Over 2 s the digits of the count (the darkest dot of
// each frame) at about 3 % in every frame, and BUSY full.
TEST(pc1403h_glass_while_print_runs_with_wait_0) {
    Pc pc;
    SKIP_UNLESS(pc.build(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    for (const char* line : {"5 WAIT 0", "10 FOR I=1 TO 100", "20 PRINT I", "30 NEXT I"}) CHECK(pc.type(line));
    CHECK(pc.key("basic"));   // RUN mode
    CHECK(pc.type("RUN"));
    const auto& glass = pc.machine->descriptor().display.glass;
    CHECK(glass.has_value());
    if (!glass) return;
    calcu::sessions::Glass g;
    float lo = 2, hi = 0, sum = 0, busyLo = 2;
    int frames = 0;
    for (int f = 0; f < 3 * 60; ++f) {
        pc.run(1.0 / 60);
        DisplayOutput o = pc.machine->readDisplay();
        g.apply(o, *glass, pc.machine->elapsed().seconds());
        if (f < 60) continue;   // the first second: the glass settles
        const Light l = light(o);
        CHECK(o.on);
        lo = std::min(lo, l.dotsMax);
        hi = std::max(hi, l.dotsMax);
        sum += l.dotsMax;
        ++frames;
        busyLo = std::min(busyLo, indicator(o, "BUSY"));
    }
    const float mean = sum / static_cast<float>(frames);
    std::printf("  WAIT 0 loop through the glass: digits %.3f to %.3f (mean %.3f), BUSY at least %.3f\n", lo, hi,
                mean, busyLo);
    CHECK(mean > 0.02f && mean < 0.04f);   // about 3 %
    CHECK(lo > 0.01f && hi < 0.06f);       // in every frame
    CHECK(busyLo > 0.95f);                 // full
}

// The 1403's glass on a single dot read at 60 frames a second: lit, it
// reaches full darkness; cleared, it is below 1 % within 0.6 s.
TEST(lcd1403_glass_full_and_no_ghost) {
    const auto glass = c1403::Lcd1403::descriptor().glass;
    CHECK(glass.has_value());
    if (!glass) return;
    calcu::sessions::Glass g;
    auto frame = [](float duty) {
        DisplayOutput o;
        o.frame = DotMatrixFrame{1, 1, {std::uint8_t(duty > 0 ? 1 : 0)}, {duty}};
        return o;
    };
    DisplayOutput o = frame(0.0f);
    g.apply(o, *glass, Seconds(0));
    int f = 1;
    for (; f <= 120; ++f) {
        o = frame(1.0f);
        g.apply(o, *glass, Seconds(f / 60.0));
    }
    CHECK_EQ(std::get<DotMatrixFrame>(o.frame).brightness[0], 1.0f);
    for (int n = 1; n <= 36; ++n, ++f) {   // 0.6 s
        o = frame(0.0f);
        g.apply(o, *glass, Seconds(f / 60.0));
    }
    CHECK(std::get<DotMatrixFrame>(o.frame).brightness[0] < 0.01f);
}

TEST(pc1403h_duty_with_dis_kept_low) {
    Pc pc;
    SKIP_UNLESS(pc.build(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    // The routine of [S:LAUE-1403-SH p.29]: LIP 5F / ANIM FE / OUTC / RTN.
    for (const char* line : {"10 POKE &FB06,18,95,96,254,223,55", "20 CALL &FB06", "30 GOTO 30"}) CHECK(pc.type(line));
    CHECK(pc.key("basic"));
    CHECK(pc.type("RUN"));
    pc.run(0.5);
    const DisplayOutput o = pc.over(1.0);
    const Light l = light(o);
    CHECK(o.on);
    CHECK_EQ(indicator(o, "BUSY"), 1.0f);
    CHECK_EQ(l.dotsMax, 0.0f);
    CHECK_EQ(l.othersMax, 0.0f);
}

TEST(pc1403h_duty_when_switched_off) {
    Pc pc;
    SKIP_UNLESS(pc.build(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    static_cast<c1403::Pc1403Machine&>(*pc.machine).board().keyboard().setPowerSwitchOff(true);
    pc.run(1.0);
    CHECK(static_cast<c1403::Pc1403Machine&>(*pc.machine).board().cpu().off());
    const DisplayOutput o = pc.over(0.5);
    const Light l = light(o);
    CHECK(!o.on);
    CHECK_EQ(indicator(o, "BUSY"), 0.0f);
    CHECK_EQ(l.dotsMax, 0.0f);
    CHECK_EQ(l.othersMax, 0.0f);
}
