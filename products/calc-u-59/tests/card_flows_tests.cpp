// The card reader as a media place, fitting, the cue card shown, presets and
// the harness, opened card files, and the card flows of the part. On the app
// session with a save folder of the test's own (tests/CardRig.hpp); the ROM
// runs.

#include "TestHarness.hpp"
#include "CardRig.hpp"
#include "../app/HarnessProduct.hpp"
#include "../app/KeyboardLayout.hpp"
#include "../app/TIShellProduct.hpp"
#include "shell/MenuModel.hpp"
#include "harness/HarnessHost.hpp"
#include "harness/Run.hpp"

using namespace cu59;
using namespace std::chrono_literals;
using testroms::CardRig;
using testroms::kProgramA;
using testroms::kProgramB;

namespace {

bool roms() { return testroms::romSet() != nullptr; }
#define NEEDS_ROMS SKIP_UNLESS(roms(), "the ROMs are not fetched (roms/fetch_roms.sh)")

const double kTop = kCardRect.y + 0.1 * kCardRect.h;   // a point in the top corners' row

/// A card "First" holding Lbl A 1 2 3 R/S on side 0, written by the machine.
void writeFirst(CardRig& r, const std::string& name = "First") {
    CHECK(r.load(CardRig::preset(kProgramA)).done);
    CHECK(r.keyWrite(1));
    CHECK(r.armFresh(name).done);
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    CHECK(r.hasCardFile(name));
}

} // namespace

// ── The place ────────────────────────────────────────────────────────────────

TEST(card_reader_place_on_ti59_only) {
    NEEDS_ROMS;
    CardRig r;
    const auto* m = r.media();
    CHECK(m && m->place("card-reader"));
    if (const auto* p = m ? m->place("card-reader") : nullptr) {
        CHECK(p->passThrough && p->sides == (std::vector<int>{0, 1}) && p->kind == "magnetic-card");
    }
    for (const char* model : {"TI-58", "TI-58C"}) {
        CHECK(r.model(model).done);
        r.runFor(50ms);
        CHECK(r.media() && !r.media()->place("card-reader"));
        CHECK(!testroms::cardPlace(r.machine()));
    }
}

TEST(card_pass_reads_or_writes_and_gives_back) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    const std::string written = r.cardFile("First");
    CHECK(CardRig::sideOf(written, 0).has_value());
    CHECK(!r.passing());
    CHECK(r.fitted() && r.fitted()->name == "First");   // it stays fitted
    // A read: the program comes back; nothing is written.
    CHECK(r.load(CardRig::preset("")).done);
    r.runFor(500ms);
    CHECK_EQ(r.progStep(1), 0);
    CHECK(r.armSaved("First.magnetcard.yaml").done);
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 11);
    CHECK_EQ(r.cardFile("First"), written);
}

TEST(card_not_taken_stays_until_the_rom_takes_it) {
    NEEDS_ROMS;
    CardRig r;
    // A program that runs and asks for no card: the card waits at the reader.
    CHECK(r.load(CardRig::preset("program:\n  keycodes: |\n    76 11 61 00 00\n")).done);   // Lbl A GTO 000: a loop
    CHECK(r.armFresh("Waiting").done);
    r.post(calcu::typing::kKey, calcu::sessions::Value::object({{"names", calcu::sessions::Value::Array{calcu::sessions::Value("A")}}}));
    r.runFor(300ms);
    CHECK(r.feed(0).done);
    r.runFor(3s);
    CHECK(r.passing());   // nothing gives it back by a time of its own
    CHECK(r.eject().done);
    CHECK(!r.passing());
    CHECK(r.fitted());
}

TEST(bank_read_at_idle_without_a_key) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    CHECK(r.load(CardRig::preset("")).done);
    CHECK(r.untilKeyReady());
    CHECK(!r.waits());   // waiting for a key only: not a card wait
    CHECK(r.armSaved("First.magnetcard.yaml").done);
    CHECK(r.feed(0).done);   // no key pressed
    CHECK(r.untilPassed());
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 11);
}

TEST(other_partition_not_stored_display_blinks) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);   // partition 479.59
    CHECK(r.load(CardRig::preset("partition: 159\n")).done);
    CHECK(r.untilKeyReady());
    CHECK(r.armSaved("First.magnetcard.yaml").done);
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 0);   // not stored
    const std::string a = testroms::displayText(r.machine());
    bool blinks = false;
    for (int i = 0; i < 20 && !blinks; ++i) {
        r.runFor(100ms);
        blinks = testroms::displayText(r.machine()) != a;
    }
    CHECK(blinks);
}

TEST(empty_side_zeroes_rom_errors_nothing_written) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset("")).done);
    CHECK(r.untilKeyReady());
    CHECK(r.armFresh("Blank").done);
    CHECK(r.feed(0).done);   // a fresh side at idle: zeroes for the ROM
    r.runFor(5s);
    if (r.passing()) CHECK(r.eject().done);   // the ROM ends the read with an error
    r.runFor(500ms);
    CHECK(!r.hasCardFile("Blank"));   // nothing written
    CHECK(r.fitted());
}

TEST(card_reader_waits_for_medium_in_write_not_at_idle) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset(kProgramA)).done);
    CHECK(r.untilKeyReady());
    CHECK(!r.waits());
    CHECK(!r.media()->place("card-reader")->waits);
    CHECK(r.keyWrite(1));   // n Write: the machine waits for a medium
    r.runFor(100ms);
    CHECK(r.media()->place("card-reader")->waits);
    // A side inserted ends the wait (the ROM writes it).
    CHECK(r.armFresh("Ends").done);
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    CHECK(!r.waits() && !r.media()->place("card-reader")->waits);
}

TEST(card_eject_keeps_whole_bank_only) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset(kProgramA)).done);
    CHECK(r.keyWrite(1));
    CHECK(r.armFresh("Half").done);
    CHECK(r.feed(0).done);
    r.runFor(10ms);   // a part of the bank only
    CHECK(r.eject().done);
    r.runFor(300ms);
    CHECK(!r.hasCardFile("Half"));   // a part of a bank is dropped
    CHECK(r.fitted());
    // A whole bank written, then Eject Card: kept.
    CardRig w;
    writeFirst(w, "Whole");
    CHECK(CardRig::sideOf(w.cardFile("Whole"), 0).has_value());
}

TEST(protected_bank_as_the_rom_does) {
    NEEDS_ROMS;
    CardRig r;
    // A protected bank (−1 Write) built from an in-file card, read back: the ROM's matter.
    CHECK(r.load(CardRig::preset("keys:\n  - card: { mem: P }\n",
                                 "magnetic-cards:\n  - card-name: P\n    sides:\n      0:\n        bank: 1\n        protected: true\n"
                                 "        program: |\n          76 11 01 91\n")).done);
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 11);   // read in
}

// ── Fitting ──────────────────────────────────────────────────────────────────

TEST(fitted_cue_card_with_bank_numbers_machine_sees_nothing) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    CHECK(r.load(CardRig::preset("")).done);
    CHECK(r.untilKeyReady());
    const auto ticks = r.ticks();
    CHECK(r.armSaved("First.magnetcard.yaml").done);
    r.runFor(300ms);
    CHECK(!r.passing() && !r.waits() && r.ticks() > ticks);
    const auto& cue = r.part().cueCard();
    CHECK(cue && cue->template_ == CueCardTemplate::MagnetCard && cue->title == "First");
    CHECK(cue && cue->bankLeft == 1 && !cue->bankRight);
    CHECK_EQ(r.progStep(1), 0);   // the machine saw nothing
    const auto* s = r.state<TICueCardState>(topics::kCueCard);
    CHECK(s && s->onShow && !s->litCorner);
}

TEST(corner_feeds_side_lit_while_in_reader_stays_fitted) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    CHECK(r.load(CardRig::preset("")).done);
    CHECK(r.untilKeyReady());
    CHECK(r.armSaved("First.magnetcard.yaml").done);
    CHECK(!r.tap(0.5, kTop));   // not a corner
    CHECK(r.tap(0.05, kTop));   // top left: side 0
    r.runFor(16ms);
    CHECK(r.part().litCardCorner() == 0);
    CHECK(r.untilPassed());
    CHECK(!r.part().litCardCorner());
    CHECK(r.fitted());
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 11);
}

TEST(corner_size_fifth_width_27_7_height) {
    CHECK(cardCornerAt(0.01, kTop) == 0);
    CHECK(cardCornerAt(0.99, kTop) == 1);
    CHECK(!cardCornerAt(0.5, kTop));
    CHECK(!cardCornerAt(0.21, kTop));
    CHECK(cardCornerAt(0.19, kTop) == 0);
    CHECK(!cardCornerAt(0.1, kCardRect.y + 0.3 * kCardRect.h));
    CHECK(cardCornerAt(0.1, kCardRect.y + 0.27 * kCardRect.h) == 0);
    CHECK(!cardCornerAt(0.1, kCardRect.y - 0.001));
}

TEST(fresh_card_title_is_name_replace_asked_written_at_first_write) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r, "Taken");
    const std::string before = r.cardFile("Taken");
    const auto asked = r.armFresh("taken");
    CHECK(!asked.done);
    CHECK_EQ(asked.reason, std::string("asks: Replace card “Taken”? Its first write replaces both sides and the cue card."));
    CHECK(r.armFresh("Taken", true).done);
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "Taken" && !r.part().cueCard()->bankLeft);
    CHECK_EQ(r.cardFile("Taken"), before);   // nothing written until the first write
    CHECK(r.load(CardRig::preset(kProgramB)).done);
    // A preset load makes a new machine: nothing fitted; fit again and write.
    CHECK(r.armFresh("Taken", true).done);
    CHECK(r.keyWrite(2));
    CHECK(r.feed(1).done);
    CHECK(r.untilPassed());
    const std::string after = r.cardFile("Taken");
    CHECK(after != before);
    CHECK(!CardRig::sideOf(after, 0).has_value());   // both sides replaced: side 0 is fresh now
    CHECK(CardRig::sideOf(after, 1).has_value());
    CHECK(after.find("title: Taken") != std::string::npos);
}

TEST(fit_replaces_nothing_while_a_card_passes) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    CHECK(r.load(CardRig::preset(kProgramB)).done);
    CHECK(r.armFresh("One").done);
    CHECK(r.armSaved("First.magnetcard.yaml").done);   // takes the place of the one before
    CHECK(r.fitted() && r.fitted()->name == "First");
    CHECK(r.keyWrite(1));
    CHECK(r.feed(0).done);
    r.runFor(5ms);
    CHECK(r.passing());
    r.armFresh("Two");
    CHECK(r.fitted() && r.fitted()->name == "First");   // nothing fitted while it passes
    CHECK(r.noticed("passing") || !r.armFresh("Three").done);
}

TEST(module_card_covers_corners_do_nothing) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.armFresh("Mine").done);
    auto mine = [&] { return r.part().cueCard() && r.part().cueCard()->title == "Mine"; };
    r.runFor(50ms);
    CHECK(mine());
    CHECK(r.step("key", "Pgm 0 1").done);
    CHECK(r.until([&] { return !mine(); }));
    CHECK(r.part().cueCard() && r.part().cueCard()->id == "ML-01");
    CHECK(!r.tap(0.05, kTop));   // not on show
    CHECK(!r.passing());
    CHECK(r.fitted());
    CHECK(r.step("key", "Pgm 0 0").done);
    CHECK(r.until(mine));
}

TEST(reset_power_cycle_cold_boot_keep_fitted_passing_card_taken_out) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    CHECK(r.load(CardRig::preset(kProgramB)).done);
    CHECK(r.armSaved("First.magnetcard.yaml").done);
    for (const auto& cmd : {calcu::startup::kResetCommand, calcu::startup::kPowerCycleCommand, calcu::startup::kColdBootCommand}) {
        CHECK(r.keyWrite(1));
        CHECK(r.feed(0).done);
        r.runFor(5ms);
        CHECK(r.passing());
        CHECK(r.operation(cmd).done);
        r.runFor(300ms);
        CHECK(!r.passing());   // taken out as by Eject Card
        CHECK(r.fitted() && r.fitted()->name == "First");
        CHECK(r.part().cueCard() && r.part().cueCard()->title == "First");
        CHECK(r.state<TICueCardState>(topics::kCueCard)->onShow);
    }
}

TEST(new_machine_has_no_card_fitted) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.armFresh("Mine").done);
    CHECK(r.model("TI-58").done);
    CHECK(r.model("TI-59").done);
    r.runFor(50ms);
    CHECK(!r.fitted() && !r.part().cueCard());
    CHECK(r.armFresh("Mine").done);
    CHECK(r.load(CardRig::preset("")).done);
    r.runFor(50ms);
    CHECK(!r.fitted() && !r.part().cueCard());
}

// ── The cue card shown ───────────────────────────────────────────────────────

TEST(cue_card_product_kind_gives_selected_program) {
    NEEDS_ROMS;
    CardRig r;
    auto selected = [&] {
        for (const auto& e : r.machine().capabilities(LibraryProgram::kKind))
            if (auto* k = calcu::machine::capabilityAs<LibraryProgram>(r.machine(), e.id)) return k->selected();
        return std::optional<int>(-1);
    };
    CHECK(!selected());
    CHECK(r.step("key", "Pgm 1 9").done);
    r.runFor(100ms);
    CHECK(selected() == 19);
    CHECK_EQ(r.part().activeProgram(), 19);
    CHECK(r.step("key", "Pgm 0 0").done);
    r.runFor(100ms);
    CHECK(!selected());
}

TEST(one_fitted_at_a_time_card_section_constant_memory) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset("cue-card:\n  title: Section\n")).done);
    r.runFor(50ms);
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "Section");
    CHECK(r.armFresh("Card").done);
    r.runFor(50ms);
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "Card");   // the card takes the section's place
    CHECK(r.load(CardRig::preset("keys:\n  - arm: { mem: X }\ncue-card:\n  title: Later\n",
                                 "magnetic-cards:\n  - card-name: X\n    sides:\n      0:\n        bank: 1\n")).done);
    r.runFor(50ms);
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "Later");   // the section after it takes its place
    CHECK(!r.state<TICueCardState>(topics::kCueCard)->onShow);
    // The constant memory file's card: tests/constant_memory_tests.cpp, on a TI-58C without a reader.
}

TEST(module_card_of_selected_program_or_fitted) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.armFresh("Mine").done);
    CHECK(r.step("key", "Pgm 0 2").done);
    r.runFor(100ms);
    CHECK(r.part().cueCard() && r.part().cueCard()->id == "ML-02");
    // A module whose program has no card in the file: the fitted card shows.
    // (Every bundled program has one; the module file decides.)
    CHECK(r.step("key", "Pgm 0 0").done);
    r.runFor(100ms);
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "Mine");
}

// The card shown is the one put there last: a program selected (its module
// cue card) or a card fitted. A program selected again shows nothing new:
// the calculator's registers do not tell it from the one selected before.
TEST(cue_card_put_there_last_shows) {
    NEEDS_ROMS;
    CardRig r;
    auto mine = [&] { return r.part().cueCard() && r.part().cueCard()->title == "Mine"; };
    auto module = [&](const char* id) { return r.part().cueCard() && r.part().cueCard()->id == id; };
    CHECK(r.step("key", "Pgm 0 1").done);
    CHECK(r.until([&] { return module("ML-01"); }));
    CHECK(r.armFresh("Mine").done);   // fitted after the program: on top
    r.runFor(50ms);
    CHECK(mine());
    CHECK(r.state<TICueCardState>(topics::kCueCard)->onShow);
    CHECK(r.step("key", "Pgm 0 2").done);   // another program after the card: on top
    CHECK(r.until([&] { return module("ML-02"); }));
    CHECK(!r.state<TICueCardState>(topics::kCueCard)->onShow);
    CHECK(r.load(CardRig::preset("cue-card:\n  title: Section\n")).done);   // a preset's own card, fitted last
    r.runFor(50ms);
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "Section");
}

// Machine ▸ Module ▸ and Program ▸: the items' own commands select a program,
// put it away and change the module.
TEST(module_and_program_menus) {
    NEEDS_ROMS;
    namespace shell = calcu::shell;
    CardRig r;
    const shell::ShellProduct product = shellProduct("1", "test");
    auto menus = [&] {
        shell::ShellInputs in;
        shell::followProductTopics(in, product);
        in.controlState = r.state<calcu::control::ControlState>(calcu::control::kControlStateTopic)->toValue();
        in.media = r.state<calcu::media::MediaState>(calcu::media::kMediaTopic)->toValue();
        in.productTopics[topics::kModulePrograms.value] = r.state<TIModulePrograms>(topics::kModulePrograms)->toValue();
        return shell::menus(in, product, shell::Traits{});
    };
    auto choose = [&](const std::string& id) {
        const auto ms = menus();
        const auto* i = shell::findItem(ms, id);
        CHECK(i && i->enabled && !i->command.value.empty());
        if (i) CHECK(r.operation(i->command, i->args).done);
        r.runFor(100ms);
    };
    auto byLabel = [&](const std::string& label) {
        const auto ms = menus();
        for (const auto& i : shell::findItem(ms, "module")->children)
            if (i.label == label) return i.id;
        return std::string();
    };
    auto ms = menus();
    // The modules by menu-sort, after the empty slot.
    const auto* module = shell::findItem(ms, "module");
    CHECK_EQ(module->children.size(), std::size_t{15});
    CHECK(module->children[0].label == "(empty)" && module->children[1].label == "Master Library" &&
          module->children[2].label == "Leisure Library" && module->children[14].label == "Agriculture");
    CHECK(module->children[1].checked);
    const auto* programs = shell::findItem(ms, "program");
    CHECK_EQ(programs->children.size(), std::size_t{27});   // 25, a separator, Unload Program
    CHECK_EQ(programs->children[0].label, std::string("01  MASTER LIBRARY DIAGNOSTIC"));
    CHECK_EQ(programs->children[24].label.substr(0, 4), std::string("25  "));
    CHECK(!shell::findItem(ms, "program-unload")->enabled);

    CHECK(r.armFresh("Mine").done);
    choose("program-12");
    CHECK_EQ(r.part().activeProgram(), 12);
    CHECK(r.part().cueCard() && r.part().cueCard()->id == "ML-12");
    ms = menus();
    CHECK(shell::findItem(ms, "program-12")->checked);
    choose("program-unload");
    CHECK_EQ(r.part().activeProgram(), 0);
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "Mine");

    // Another module, the simulator, then the empty slot.
    choose(byLabel("Agriculture"));
    ms = menus();
    CHECK_EQ(shell::findItem(ms, "program")->children.size(), std::size_t{18});   // 16, its empty program 17 left out
    CHECK_EQ(shell::findItem(ms, "program-2")->label, std::string("02  DATA STORAGE AND RETRIEVAL"));
    // The simulator's other programs are its own: not in the list, but they can be keyed in.
    choose(byLabel("RPN Simulator"));
    ms = menus();
    CHECK_EQ(shell::findItem(ms, "program")->children.size(), std::size_t{3});
    CHECK(r.step("key", "Pgm 1 7").done);
    r.runFor(600ms);
    CHECK_EQ(r.part().activeProgram(), 17);
    CHECK(r.part().cueCard() && r.part().cueCard()->row1 == "INTERNAL MODULE USE");
    ms = menus();
    CHECK(shell::findItem(ms, "program-unload")->enabled);
    choose(byLabel("(empty)"));
    ms = menus();
    CHECK(!shell::findItem(ms, "program")->enabled);
    CHECK_EQ(shell::findItem(ms, "program")->reason, std::string("No module in the slot."));
    // What the card area's pop-up shows then: one line that says why.
    const auto& none = shell::findItem(ms, "program")->children;
    CHECK(none.size() == 1 && !none[0].enabled && none[0].label == "No module in the slot.");
}

// A click on the card area offers the programs: no card, or a module's.
TEST(card_area_picks_a_program_without_a_card_of_ones_own) {
    NEEDS_ROMS;
    CardRig r;
    auto picks = [&] {
        r.runFor(600ms);
        return r.state<TICueCardState>(topics::kCueCard)->picksProgram();
    };
    CHECK(!r.part().cueCard() && picks());
    CHECK(r.step("key", "Pgm 0 3").done);
    CHECK(picks() && r.part().cueCard()->id == "ML-03");
    CHECK(r.armFresh("Mine").done);
    CHECK(!picks() && r.part().cueCard()->title == "Mine");
    CHECK(r.step("key", "Pgm 0 4").done);   // the module's card over the fitted one
    CHECK(picks());
    CHECK(r.step("key", "Pgm 0 0").done);
    CHECK(!picks());
    CHECK(r.load("format-version: 2\nmodel: TI-59\ncue-card:\n  title: Own\n").done);
    CHECK(!picks() && r.part().cueCard()->title == "Own");
}

TEST(cue_card_follows_within_half_a_second) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.step("key", "Pgm 0 3").done);
    const auto start = r.now;
    CHECK(r.until([&] { return r.part().cueCard() && r.part().cueCard()->id == "ML-03"; }, 500ms));
    CHECK(r.now - start <= 500ms);
}

// ── Presets and the harness ──────────────────────────────────────────────────

namespace {
const std::string kCardX = "magnetic-cards:\n  - card-name: X\n    cue-card:\n      title: In file\n    sides:\n      0:\n"
                           "        bank: 1\n        program: |\n          76 11 01 02 03 91\n";
const std::string kLoop = "program:\n  keycodes: |\n    76 11 61 00 00\n";   // Lbl A GTO 000
}

TEST(preset_card_finishes_when_passed_and_fitted) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset("keys:\n  - card: { mem: X }\n  - wait: 1s\n", kCardX)).done);
    CHECK_EQ(r.progStep(1), 11);
    CHECK(!r.passing());
    CHECK(r.fitted() && r.fitted()->name == "X");   // every card is fitted after it has passed
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "In file" && r.part().cueCard()->bankLeft == 1);
}

TEST(preset_arm_finishes_when_fitted) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset("keys:\n  - arm: { mem: X }\n  - wait: 500ms\n", kCardX)).done);
    CHECK(r.fitted() && r.fitted()->name == "X" && !r.passing());
    CHECK_EQ(r.progStep(1), 0);   // fitted, not read
    CHECK(r.tap(0.05, kTop));     // the user feeds it
    CHECK(r.untilPassed());
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 11);
}

TEST(preset_card_not_taken_fails_after_timeout_last_item_not_waited) {
    NEEDS_ROMS;
    CardRig r;
    const auto failed = r.load(CardRig::preset(kLoop + "keys:\n  - key: A\n  - skip-wait:\n  - card: { mem: X }\n  - wait: 1s\n",
                                               "timeout: 2\n" + kCardX));
    CHECK(!failed.done && failed.reason.find("has not passed after the timeout") != std::string::npos);
    CardRig last;
    CHECK(last.load(CardRig::preset(kLoop + "keys:\n  - key: A\n  - skip-wait:\n  - card: { mem: X }\n", "timeout: 2\n" + kCardX)).done);
    CHECK(last.passing());   // as the last item it is not waited for
}

TEST(ti58_refuses_card_arm_and_magnetic_cards) {
    NEEDS_ROMS;
    CardRig r;
    for (const char* model : {"TI-58", "TI-58C"}) {
        const std::string head = std::string("format-version: 2\nmodel: ") + model + "\n";
        CHECK(!r.load(head + "keys:\n  - card: { mem: X }\n").done);
        CHECK(!r.load(head + "keys:\n  - arm: { mem: X }\n").done);
        CHECK(!r.load(head + kCardX).done);
    }
}

TEST(harness_commands_card_and_arm) {
    NEEDS_ROMS;
    auto product = makeHarnessProduct();
    calcu::testing::TempFolder save("calcu59-harness-cards");
    std::string error;
    calcu::harness::RunOptions o;
    o.saveFolder = save.str();
    auto server = calcu::harness::Server::start(*product, o, &error);
    CHECK(server != nullptr);
    if (!server) return;
    CHECK_EQ(server->line("c59 program 76 11 01 02 03 91").text, std::string("done\n"));
    CHECK_EQ(server->line("key 1 Write").text, std::string("done\n"));
    CHECK_EQ(server->line("card { mem: X, side: 1 }").text, std::string("done\n"));   // the harness's card command
    CHECK_EQ(server->line("saveas { card: X, as: live, name: Saved }").text, std::string("done\n"));
    CHECK(testroms::fs::exists(save.path() / "Saved.magnetcard.yaml"));
    CHECK_EQ(server->line("arm { name: Saved }").text, std::string("done\n"));
    const std::string media = server->line("state media").text;
    CHECK(media.find("Saved") != std::string::npos);
    server->finish();
}

TEST(card_items_read_bank_program_data_protected_partition) {
    NEEDS_ROMS;
    CardRig r;
    const std::string cards = "magnetic-cards:\n  - card-name: D\n    description: data\n    sides:\n      1:\n        bank: 4\n"
                              "        protected: false\n        partition: 159\n        data:\n          00: 1.5\n          29: 2.25e-7\n";
    CHECK(r.load(CardRig::preset("keys:\n  - card: { mem: D, side: 1 }\n  - wait: 1s\n", cards)).done);
    CHECK(r.fitted() && r.fitted()->name == "D");
    const auto c = magneticCardOf(r.fitted()->content);
    CHECK(c && sideBank(c->sides[1]) == 4 && std::holds_alternative<std::monostate>(c->sides[0]));
    // Read by the ROM only with the partition of the item = the calculator's: here 159 ≠ 479.
    CHECK(r.reg(0) == 0.0);
    CHECK(r.load(CardRig::preset("partition: 159\nkeys:\n  - card: { mem: D, side: 1 }\n  - wait: 1s\n", cards)).done);
    CHECK_EQ(r.reg(0), 1.5);
    CHECK_EQ(r.reg(29), 2.25e-7);
}

TEST(card_items_outside_the_bank_or_two_names_refused) {
    NEEDS_ROMS;
    CardRig r;
    const std::string side = "    sides:\n      0:\n        bank: 3\n";
    const auto outside = r.load(CardRig::preset("", "magnetic-cards:\n  - card-name: A\n" + side + "        data:\n          29: 1\n"));
    CHECK(!outside.done && outside.reason.find("not in bank 3") != std::string::npos);
    const auto step = r.load(CardRig::preset("", "magnetic-cards:\n  - card-name: A\n" + side + "        program: |\n          100 01 1\n"));
    CHECK(!step.done && step.reason.find("not in bank 3") != std::string::npos);
    const auto twice = r.load(CardRig::preset("", "magnetic-cards:\n  - card-name: A\n" + side + "  - card-name: a\n" + side));
    CHECK(!twice.done && twice.reason.find("given twice") != std::string::npos);
    const auto unknown = r.load(CardRig::preset("", "magnetic-cards:\n  - card-name: A\n" + side + "        colour: red\n"));
    CHECK(!unknown.done && unknown.reason.find("colour") != std::string::npos);
    const auto noBank = r.load(CardRig::preset("", "magnetic-cards:\n  - card-name: A\n    sides:\n      0:\n        protected: true\n"));
    CHECK(!noBank.done && noBank.reason.find("bank:") != std::string::npos);
}

TEST(side_last_written_kept_through_reset_until_load) {
    NEEDS_ROMS;
    CardRig r;
    // X side 0 defined; a program writes bank 1 to it; Reset, power cycle, Cold boot keep it.
    CHECK(r.load(CardRig::preset(kProgramB + "keys:\n  - key: 1 Write\n  - card: { mem: X }\n  - wait: 1s\n", kCardX)).done);
    for (const auto& cmd : {calcu::startup::kResetCommand, calcu::startup::kPowerCycleCommand, calcu::startup::kColdBootCommand}) {
        CHECK(r.operation(cmd).done);
        CHECK(r.untilKeyReady());
        CHECK(r.feed(0).done);   // the fitted in-file card gives back what was written
        CHECK(r.untilPassed());
        r.runFor(1s);
        CHECK_EQ(r.progStep(1), 12);   // Lbl B, not the definition's Lbl A
    }
    // The next load: as the item defines it.
    CHECK(r.load(CardRig::preset("keys:\n  - card: { mem: X }\n  - wait: 1s\n", kCardX)).done);
    CHECK_EQ(r.progStep(1), 11);
}

TEST(undefined_mem_is_fresh_logged_saved_only_by_saveas) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset(kProgramA + "keys:\n  - key: 1 Write\n  - card: { mem: New }\n  - wait: 1s\n")).done);
    CHECK(r.fitted() && r.fitted()->name == "New");
    CHECK(!r.hasCardFile("New"));   // not saved without saveas:
    CHECK(r.load(CardRig::preset(kProgramA + "keys:\n  - key: 1 Write\n  - card: { mem: New }\n  - wait: 1s\n"
                                 "  - saveas: { card: New, as: live, name: New }\n")).done);
    CHECK(r.hasCardFile("New"));
    CHECK(CardRig::sideOf(r.cardFile("New"), 0).has_value());
    CHECK(r.cardFile("New").find("title: New") != std::string::npos);   // a card saved without a cue card
}

TEST(one_name_one_card_two_steps_fill_two_sides) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset(kProgramA + "keys:\n  - key: 1 Write\n  - card: { mem: Two }\n  - key: 2 Write\n"
                                 "  - card: { mem: Two, side: 1 }\n  - saveas: { card: Two, as: live, name: Two }\n")).done);
    const std::string text = r.cardFile("Two");
    CHECK(CardRig::sideOf(text, 0).has_value() && CardRig::sideOf(text, 1).has_value());
    const auto s0 = CardRig::sideOf(text, 0), s1 = CardRig::sideOf(text, 1);
    CHECK(s0 && s1 && bankOfPageByte((*s0)[2]) == 1 && bankOfPageByte((*s1)[2]) == 2);
}

TEST(missing_or_unreadable_card_refuses_preset) {
    NEEDS_ROMS;
    CardRig r;
    const auto missing = r.load(CardRig::preset("keys:\n  - card: { name: Nowhere }\n"));
    CHECK(!missing.done && missing.reason.find("no magnetic card") != std::string::npos);
    const auto noFile = r.load(CardRig::preset("keys:\n  - arm: { file: nowhere.magnetcard.yaml }\n"));
    CHECK(!noFile.done);
    r.writeCardFile("Bad", "format: ti59-magnetic-card\nformat-version: 3\ncard-name: Bad\nsides:\n  0:\n    bank: 1\n");
    r.send(calcu::media::kRefreshCommand);
    const auto bad = r.load(CardRig::preset("keys:\n  - card: { file: " + (r.folder.path() / "Bad.magnetcard.yaml").string() + " }\n"));
    CHECK(!bad.done && bad.reason.find("cannot be read") != std::string::npos);
}

// ── The part's card flows ────────────────────────────────────────────────────

TEST(part_writes_and_reads_a_card) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r, "card");
    CHECK(r.load(CardRig::preset("")).done);
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 0);
    CHECK(r.armSaved("card.magnetcard.yaml").done);
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 11);
    CHECK(r.notices().empty());
}

// A card file opened (dropped) is fitted where it lies and read at idle;
// read, not written.
TEST(card_fitted_where_it_lies_read_at_idle) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    const std::string card = r.cardFile("First");
    calcu::testing::TempFolder elsewhere("calcu59-dropped");
    elsewhere.write("dropped.magnetcard.yaml", card);
    CHECK(r.load(CardRig::preset("")).done);
    r.runFor(1s);
    CHECK(r.drop("dropped.magnetcard.yaml", elsewhere / "dropped.magnetcard.yaml"));
    CHECK(r.fitted() && !r.passing());   // not fed until a corner is tapped
    r.runFor(500ms);
    CHECK_EQ(r.progStep(1), 0);
    CHECK(r.feed(0).done);
    r.runFor(16ms);
    CHECK(r.part().litCardCorner() == 0);
    CHECK(r.untilPassed());
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 11);
    CHECK_EQ(testroms::readFile(elsewhere / "dropped.magnetcard.yaml").value_or(""), card);
    CHECK(!r.hasCardFile("dropped"));   // nothing imported
}

// Written back where it lies.
TEST(card_fitted_where_it_lies_written_back) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    calcu::testing::TempFolder elsewhere("calcu59-dropped");
    elsewhere.write("dropped.magnetcard.yaml", r.cardFile("First"));
    CHECK(r.load(CardRig::preset(kProgramB)).done);
    CHECK(r.keyWrite(1));
    CHECK(r.drop("dropped.magnetcard.yaml", elsewhere / "dropped.magnetcard.yaml"));
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    const std::string after = testroms::readFile(elsewhere / "dropped.magnetcard.yaml").value_or("");
    CHECK(after != r.cardFile("First"));
    CHECK(!r.hasCardFile("dropped"));
    CHECK(r.load(CardRig::preset("")).done);
    r.runFor(1s);
    CHECK(r.drop("dropped.magnetcard.yaml", elsewhere / "dropped.magnetcard.yaml"));
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    r.runFor(1s);
    CHECK_EQ(r.progStep(1), 12);
    // In a Web frontend (no path) it is imported and fitted.
    CHECK(r.drop("Uploaded.magnetcard.yaml", "", writeMagneticCardFile(TIMagneticCardData{}, "Uploaded", "", false, std::nullopt, "")));
    CHECK(r.hasCardFile("Uploaded") && r.fitted() && r.fitted()->name == "Uploaded");
}

// An opened card whose file is a template is never written.
TEST(template_card_opened_never_written) {
    NEEDS_ROMS;
    CardRig r;
    calcu::testing::TempFolder elsewhere("calcu59-dropped");
    const std::string tpl = writeMagneticCardFile(TIMagneticCardData{}, "Tpl", "", true, std::nullopt, "");
    elsewhere.write("tpl.magnetcard.yaml", tpl);
    CHECK(r.load(CardRig::preset(kProgramA)).done);
    CHECK(r.keyWrite(1));
    CHECK(r.drop("tpl.magnetcard.yaml", elsewhere / "tpl.magnetcard.yaml"));
    CHECK(r.fitted() && r.fitted()->isTemplate);
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    CHECK_EQ(testroms::readFile(elsewhere / "tpl.magnetcard.yaml").value_or(""), tpl);
    CHECK(r.fitted() && r.fitted()->unsaved);   // what was written stays with the fitted card
}

// A card on a model without a reader is refused with a notice.
TEST(opened_card_refused_on_ti58_and_ti58c_with_notice) {
    NEEDS_ROMS;
    CardRig r;
    calcu::testing::TempFolder elsewhere("calcu59-dropped");
    elsewhere.write("c.magnetcard.yaml", writeMagneticCardFile(TIMagneticCardData{}, "c", "", false, std::nullopt, ""));
    for (const char* m : {"TI-58", "TI-58C"}) {
        CHECK(r.model(m).done);
        const auto before = r.notices().size();
        CHECK(!r.drop("c.magnetcard.yaml", elsewhere / "c.magnetcard.yaml") || r.notices().size() > before);
        r.runFor(100ms);
        CHECK(r.notices().size() > before);
        CHECK(!r.fitted());
    }
}

// A card opened while one passes is refused, nothing imported.
TEST(card_while_one_passes_refused_nothing_imported) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    const std::string card = r.cardFile("First");
    calcu::testing::TempFolder elsewhere("calcu59-dropped");
    elsewhere.write("one.magnetcard.yaml", card);
    elsewhere.write("two.magnetcard.yaml", card);
    CHECK(r.load(CardRig::preset(kProgramB)).done);
    CHECK(r.drop("one.magnetcard.yaml", elsewhere / "one.magnetcard.yaml"));
    CHECK(r.drop("two.magnetcard.yaml", elsewhere / "two.magnetcard.yaml"));   // takes the place of the one before
    CHECK(r.fitted() && r.fitted()->path == elsewhere / "two.magnetcard.yaml");
    CHECK(r.keyWrite(1));
    CHECK(r.feed(0).done);
    r.runFor(5ms);
    CHECK(r.passing());
    const auto before = r.notices().size();
    r.drop("Three.magnetcard.yaml", "", card);   // an upload while one passes
    r.runFor(16ms);
    CHECK(r.notices().size() > before);
    CHECK(!r.hasCardFile("Three") && !r.hasCardFile("First-1"));
    CHECK(r.fitted() && r.fitted()->path == elsewhere / "two.magnetcard.yaml");
}

TEST(fresh_card_writes_both_sides_into_one_file) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset(kProgramA)).done);
    CHECK(r.armFresh("Fresh").done);
    CHECK(r.part().cueCard() && r.part().cueCard()->title == "Fresh" && !r.part().cueCard()->bankLeft && !r.part().cueCard()->bankRight);
    CHECK(r.keyWrite(1));
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    CHECK(r.untilKeyReady());
    CHECK(r.keyWrite(2));
    CHECK(r.feed(1).done);
    CHECK(r.untilPassed());
    const std::string text = r.cardFile("Fresh");
    CHECK(CardRig::sideOf(text, 0) && CardRig::sideOf(text, 1));
    CHECK(r.part().cueCard() && r.part().cueCard()->bankLeft == 1 && r.part().cueCard()->bankRight == 2);   // the corners show what was written
    // Side 1 reads bank 2; the card stays fitted after the pass.
    CHECK(r.load(CardRig::preset("")).done);
    r.runFor(1s);
    CHECK(!r.fitted());
    CHECK(r.armSaved("Fresh.magnetcard.yaml").done);
    CHECK(r.tap(0.9, kTop));
    r.runFor(16ms);
    CHECK(r.part().litCardCorner() == 1);
    CHECK(r.untilPassed());
    CHECK(!r.part().litCardCorner());
    CHECK(r.fitted());
}

TEST(a_side_can_hold_any_bank_and_the_corner_follows) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset(kProgramA)).done);
    CHECK(r.armFresh("c").done);
    CHECK(r.keyWrite(1));
    CHECK(r.feed(1).done);
    CHECK(r.untilPassed());
    CHECK(r.untilKeyReady());
    CHECK(r.keyWrite(1));
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    CHECK(r.part().cueCard() && r.part().cueCard()->bankLeft == 1 && r.part().cueCard()->bankRight == 1);
}

TEST(write_keeps_the_side_changed_elsewhere_and_refuses_a_broken_file) {
    NEEDS_ROMS;
    CardRig r;
    writeFirst(r);
    const auto first = CardRig::sideOf(r.cardFile("First"), 0);
    // "Shared" holds only side 1 by now (written by another device after it was fitted).
    auto other = std::make_shared<TIMagneticCardData>();
    r.writeCardFile("Shared", writeMagneticCardFile(TIMagneticCardData{}, "Shared", "", false, std::nullopt, ""));
    r.send(calcu::media::kRefreshCommand);
    CHECK(r.load(CardRig::preset(kProgramB)).done);
    CHECK(r.armSaved("Shared.magnetcard.yaml").done);
    other->sides[1] = *first;
    r.writeCardFile("Shared", writeMagneticCardFile(*other, "Shared", "", false, std::nullopt, ""));
    CHECK(r.keyWrite(1));
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    const std::string merged = r.cardFile("Shared");
    CHECK(CardRig::sideOf(merged, 0) && CardRig::sideOf(merged, 1) == first);
    // A broken file at the next write: left alone, reported.
    CHECK(r.untilKeyReady());
    r.writeCardFile("Shared", "format: ti59-magnetic-card\nformat-version: 3\nbroken");
    CHECK(r.keyWrite(1));
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    CHECK_EQ(r.cardFile("Shared"), std::string("format: ti59-magnetic-card\nformat-version: 3\nbroken"));
    CHECK(r.noticed("could not be saved"));
}

TEST(fresh_card_replaces_the_file_of_that_name_at_its_first_write_only) {
    NEEDS_ROMS;
    CardRig r;
    auto held = std::make_shared<TIMagneticCardData>();
    held->sides[1] = std::vector<std::uint8_t>(kCardBankBytes, 0x10);
    const std::string before = writeMagneticCardFile(*held, "same", "", false, std::nullopt, "");
    r.writeCardFile("same", before);
    r.send(calcu::media::kRefreshCommand);
    CHECK(r.load(CardRig::preset(kProgramA)).done);
    CHECK(!r.armFresh("same").done);   // the replace question first
    CHECK(r.armFresh("same", true).done);
    CHECK_EQ(r.cardFile("same"), before);   // still there
    CHECK(r.keyWrite(1));
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    const std::string after = r.cardFile("same");
    CHECK(CardRig::sideOf(after, 0).has_value() && !CardRig::sideOf(after, 1).has_value());   // replaced whole at the first write
    // An unreadable file of that name is never replaced: the fresh card gets its own.
    r.writeCardFile("other", "whatever was here");
    r.send(calcu::media::kRefreshCommand);
    CHECK(r.untilKeyReady());
    CHECK(r.armFresh("other").done);
    CHECK(r.keyWrite(1));
    CHECK(r.feed(0).done);
    CHECK(r.untilPassed());
    CHECK_EQ(r.cardFile("other"), std::string("whatever was here"));
    CHECK(CardRig::sideOf(testroms::readFile((r.folder.path() / "other-1.magnetcard.yaml").string()).value_or(""), 0).has_value());
}

TEST(blank_side_fed_at_partition_0_writes_nothing) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.step("key", "0 Op 1 7").done);
    r.runFor(1s);
    CHECK(r.armFresh("blank").done);
    CHECK(r.feed(0).done);
    r.runFor(5s);
    if (r.passing()) CHECK(r.eject().done);
    r.runFor(500ms);
    CHECK(!r.hasCardFile("blank"));
    CHECK(r.fitted());
}

TEST(card_armed_and_never_used_logged) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset("keys:\n  - arm: { mem: X }\n", kCardX)).done);
    CHECK(r.load(CardRig::preset("")).done);   // the next build
    CHECK(r.logged("was armed and never fed"));
}

TEST(card_written_then_inserted) {
    NEEDS_ROMS;
    CardRig r;
    CHECK(r.load(CardRig::preset(kProgramA + "keys:\n  - key: 1 Write\n  - card: { mem: W }\n  - wait: 1s\n"
                                 "  - key: CP\n  - card: { mem: W }\n  - wait: 1s\n")).done);
    CHECK_EQ(r.progStep(1), 11);   // read back what was written to the in-file card
}
