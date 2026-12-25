// The controls kind. The test printer's
// switches `online`, `trace` and key `feed`.
#include "TestHarness.hpp"
#include "TestMachines.hpp"
#include "peripherals/Controls.hpp"

using namespace calcu::machine;
using namespace calcu::machine::test;
using namespace calcu::peripherals;

namespace {
const PlacePath kAt{{PlaceName{"printer"}}};
const Owner kOwner = PeripheralOwner{kPrinter, kAt};

std::unique_ptr<TestMachine> withPrinter(std::vector<SwitchPosition> switches = {}) {
    PeripheralRequest r = peripheralAt(testCatalogue(), "printer", kPrinter);
    r.switches = std::move(switches);
    return buildTestMachine(kSeg, std::nullopt, {r});
}

bool stateOf(Machine& m, const char* id) {
    for (const auto& c : controlsOf(m, kOwner))
        if (c.id == ControlId{id}) return c.on;
    return false;
}
} // namespace

TEST(controls_listed_with_id_form_state) {
    auto m = withPrinter();
    CHECK(m != nullptr);
    if (!m) return;
    const auto entries = m->capabilities(Controls::kKind);
    CHECK(entries.size() == 1 && entries[0].owner == kOwner && entries[0].id == CapabilityId{"printer/controls"});
    const auto list = controlsOf(*m, kOwner);
    // The labels: the ID without one, the label without a short one.
    const std::vector<ControlInfo> want{{ControlId{"online"}, ControlForm::Switch, false, "online", "online"},
                                        {ControlId{"feed"}, ControlForm::Key, false, "Feed", "FD"},
                                        {ControlId{"trace"}, ControlForm::Switch, false, "T", "T"}};
    CHECK(list == want);   // the descriptor's order, IDs, forms, labels, up and off
    // A control is named by owner and ID: another owner has its own.
    const Catalogue& cat = testCatalogue();
    auto dot = buildTestMachine(kDot);
    CHECK(dot && !dot->attach(peripheralAt(cat, "a", kHub), cat).refused);
    PeripheralRequest one = peripheralAt(cat, "a", kPrinter), two = one;
    one.place = PlacePath{{PlaceName{"a"}, PlaceName{"jack"}}};
    two.place = one.place;
    CHECK(dot && !dot->attach(one, cat).refused && !dot->attach(two, cat).refused);
    if (!dot) return;
    CHECK(controlsOf(*dot, PeripheralOwner{kPrinter, one.place}).size() == 3);
    // Without the peripheral, no controls.
    auto bare = buildTestMachine(kSeg);
    CHECK(bare && bare->capabilities(Controls::kKind).empty() && controlsOf(*bare, kOwner).empty());
}

TEST(control_press_release_at_tick_counts) {
    auto m = withPrinter();
    CHECK(m != nullptr);
    if (!m) return;
    Controls* c = controlsCapability(*m, kOwner);
    CHECK(c != nullptr);
    if (!c) return;
    m->advance(1000);
    const Ticks down = m->tickCount();
    CHECK(c->press(ControlId{"feed"}) == ControlCall::Done);
    CHECK(stateOf(*m, "feed"));
    m->advance(2500);
    const Ticks up = m->tickCount();
    CHECK(c->release(ControlId{"feed"}) == ControlCall::Done);
    CHECK(!stateOf(*m, "feed"));
    const std::vector<ControlEvent> want{{kAt, ControlId{"feed"}, true, down}, {kAt, ControlId{"feed"}, false, up}};
    CHECK(m->controlEvents() == want);
}

TEST(switch_position_seen_and_reported) {
    auto m = withPrinter();
    CHECK(m != nullptr);
    if (!m) return;
    Controls* c = controlsCapability(*m, kOwner);
    CHECK(c != nullptr);
    if (!c) return;
    CHECK(c->set(ControlId{"trace"}, true) == ControlCall::Done);
    CHECK(stateOf(*m, "trace") && !stateOf(*m, "online"));
    CHECK(m->controlEvents().size() == 1 && m->controlEvents()[0].id == ControlId{"trace"} && m->controlEvents()[0].on);
    CHECK(c->set(ControlId{"trace"}, false) == ControlCall::Done);
    CHECK(!stateOf(*m, "trace") && m->controlEvents().size() == 2 && !m->controlEvents()[1].on);
}

TEST(restore_from_request) {
    // The positions handed in with the attach: where the peripheral starts.
    auto m = withPrinter({SwitchPosition{ControlId{"trace"}, true}, SwitchPosition{ControlId{"feed"}, true},
                          SwitchPosition{ControlId{"no-such"}, true}});
    CHECK(m != nullptr);
    if (!m) return;
    CHECK(stateOf(*m, "trace") && !stateOf(*m, "online"));
    CHECK(!stateOf(*m, "feed"));   // a key is not a position
    CHECK(m->controlEvents().empty());
    // The same through attach, after a detach.
    const Catalogue& cat = testCatalogue();
    CHECK(!m->detach(kAt, kPrinter, cat).refused);
    PeripheralRequest r = peripheralAt(cat, "printer", kPrinter);
    r.switches = {SwitchPosition{ControlId{"online"}, true}};
    CHECK(!m->attach(r, cat).refused);
    CHECK(stateOf(*m, "online") && !stateOf(*m, "trace"));
}

TEST(unknown_control_refused) {
    auto m = withPrinter();
    CHECK(m != nullptr);
    if (!m) return;
    Controls* c = controlsCapability(*m, kOwner);
    CHECK(c != nullptr);
    if (!c) return;
    const auto before = c->list();
    CHECK(c->press(ControlId{"PRINT"}) == ControlCall::UnknownControl);
    CHECK(c->release(ControlId{"PRINT"}) == ControlCall::UnknownControl);
    CHECK(c->set(ControlId{"write-protect"}, true) == ControlCall::UnknownControl);
    CHECK(c->list() == before && m->controlEvents().empty());
}

// A peripheral's controls are not the machine's own (those of its components).
TEST(peripheral_controls_are_not_the_machines) {
    auto m = withPrinter();
    CHECK(m != nullptr);
    if (!m) return;
    CHECK(machineControlsOf(*m).empty());
    CHECK(machineControl(*m, "trace") == nullptr);
}

TEST(wrong_form_refused) {
    auto m = withPrinter();
    CHECK(m != nullptr);
    if (!m) return;
    Controls* c = controlsCapability(*m, kOwner);
    CHECK(c != nullptr);
    if (!c) return;
    const auto before = c->list();
    CHECK(c->press(ControlId{"trace"}) == ControlCall::WrongForm);
    CHECK(c->set(ControlId{"feed"}, true) == ControlCall::WrongForm);
    CHECK(c->list() == before && m->controlEvents().empty());
}

// A slide: moved to a position by name in any case, or a step on, turning at
// its ends; the owner hears each move once, and not what it reports itself.
TEST(slide_moves_and_steps_between_its_ends) {
    std::vector<std::string> heard;
    ControlTable t({ControlDescriptor{ControlId{"slide"}, ControlForm::Slide, "", "", {"off", "run", "pro", "rsv"}},
                    ControlDescriptor{ControlId{"power"}, ControlForm::Switch},
                    ControlDescriptor{ControlId{"feed"}, ControlForm::Key}},
                   nullptr, [&](const ControlId& id, const std::string& p) { heard.push_back(id.value + " " + p); });
    const ControlId slide{"slide"}, power{"power"};
    const auto at = [&] { return positionOf(t.list()[0]); };
    CHECK_EQ(at(), std::string("off"));
    std::string path;
    for (int i = 0; i < 7; ++i) {
        CHECK(t.move(slide, "step") == ControlCall::Done);
        path += at() + " ";
    }
    CHECK_EQ(path, std::string("run pro rsv pro run off run "));
    CHECK_EQ(heard.size(), std::size_t(7));
    CHECK(t.move(slide, "PRO") == ControlCall::Done);
    CHECK(t.move(slide, "pro") == ControlCall::Done);   // it is there: no move
    CHECK(heard.size() == 8 && heard.back() == "slide pro");
    t.moved(slide, "run");                              // the owner moved it down: a step goes on down
    CHECK(at() == "run" && heard.size() == 8);
    CHECK(t.move(slide, "step") == ControlCall::Done);
    CHECK_EQ(at(), std::string("off"));
    CHECK(t.move(slide, "cal") == ControlCall::UnknownPosition);
    CHECK(t.set(slide, true) == ControlCall::WrongForm);
    CHECK(t.move(ControlId{"feed"}, "step") == ControlCall::WrongForm);
    CHECK(t.move(ControlId{"lamp"}, "step") == ControlCall::UnknownControl);
    // A switch has the positions on and off.
    CHECK(t.move(power, "step") == ControlCall::Done && t.on(power));
    CHECK_EQ(positionOf(t.list()[1]), std::string("on"));
    CHECK(t.move(power, "Off") == ControlCall::Done && !t.on(power));
    CHECK(t.move(power, "run") == ControlCall::UnknownPosition);
    CHECK(positionOf(t.list()[2]).empty());
}
