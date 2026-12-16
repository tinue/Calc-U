#include "MediaFixture.hpp"
#include "TestHarness.hpp"

// The pickers and choosing.

using namespace calcu;
using namespace calcu::media;
using namespace calcu::media::test;

namespace {

FixtureOptions slotFixture() {
    FixtureOptions o;
    o.prepare = [](auto& s, auto& b) {
        b.write("modules/Zeta.testmodule.yaml", moduleFile("Zeta", "z").text());
        b.write("modules/Alpha.testmodule.yaml", moduleFile("Alpha", "a").text());
        TestFile mine = moduleFile("Mine", "m", true);
        mine.description = "My own template";
        s.write("Mine.testmodule.yaml", mine.text());
        s.write("b.testmodule.yaml", moduleFile("B", "b").text());
        s.write("a.testmodule.yaml", moduleFile("a", "a").text());
    };
    return o;
}

FixtureOptions onDot() {
    FixtureOptions o;
    o.model = "test-dot";
    o.hosting = sessions::Hosting::Paced;
    o.prepare = [](auto& s, auto& b) {
        b.write("disks/Formatted.testdisk.yaml", disk("Formatted", "").text());
        s.write("Work.testdisk.yaml", disk("Work", "w").text());
        s.write("Other.testdisk.yaml", disk("Other", "o").text());
        TestFile old = disk("Old", "x");
        old.version = 1;
        s.write("Old.testdisk.yaml", old.text());
    };
    return o;
}

Value choose(const std::string& place, const std::string& entry) { return Value::object({{"place", place}, {"entry", entry}}); }

// The picker of a place as the topic sends it: "<group>:<label>".
std::vector<std::string> labels(const MediaFixture& f, const std::string& place) {
    std::vector<std::string> out;
    const Value v = f.state()->toValue();
    for (const Value& p : *v.find("places")->elements()) {
        if (*p.find("place")->string() != place) continue;
        for (const Value& e : *p.find("picker")->elements())
            out.push_back(*e.find("group")->string() + ":" + *e.find("label")->string());
    }
    return out;
}

} // namespace

TEST(picker_order_empty_templates_instances_modules) {
    MediaFixture f(slotFixture());
    const std::vector<std::string> want = {"empty:",
                                           "bundled-template:Alpha",
                                           "bundled-template:Test memory module",
                                           "bundled-template:Zeta",
                                           "user-template:Mine",
                                           "instance:a",
                                           "instance:B",
                                           "module:Test module",
                                           "module:Test ROM module"};
    CHECK(labels(f, "slot-1") == want);
}

// Templates by their `menu-sort` (a file's key, a catalogue template's
// templateSort), then by name; instances by name whatever they carry.
TEST(picker_templates_by_menu_sort) {
    FixtureOptions o = slotFixture();
    const auto prepare = o.prepare;
    o.prepare = [prepare](auto& s, auto& b) {
        prepare(s, b);
        const auto keyed = [](std::string name, int sort, bool asTemplate) {
            TestFile t = moduleFile(std::move(name), "k", asTemplate);
            t.menuSort = sort;
            return t.text();
        };
        b.write("modules/Zeta.testmodule.yaml", keyed("Zeta", 10, true));
        b.write("modules/Alpha.testmodule.yaml", keyed("Alpha", 20, true));
        s.write("Aaa.testmodule.yaml", keyed("Aaa", 5, true));
        s.write("b.testmodule.yaml", keyed("B", -1, false));
    };
    o.kinds = [](std::vector<KindDecl>& kinds) {
        for (KindDecl& k : kinds)
            if (k.heldBy == HeldBy::ModuleSlot) k.templateSort = [](const machine::PeripheralDescriptor&) { return 15; };
    };
    MediaFixture f(o);
    const std::vector<std::string> want = {"empty:",
                                           "bundled-template:Zeta",
                                           "bundled-template:Test memory module",
                                           "bundled-template:Alpha",
                                           "user-template:Mine",
                                           "user-template:Aaa",
                                           "instance:a",
                                           "instance:B",
                                           "module:Test module",
                                           "module:Test ROM module"};
    CHECK(labels(f, "slot-1") == want);
}

TEST(picker_tooltip_is_description) {
    MediaFixture f(slotFixture());
    for (const auto& e : f.place("slot-1")->picker) {
        if (e.label == "Mine") CHECK(e.tooltip == std::optional<std::string>("My own template"));
        if (e.label == "Zeta") CHECK(!e.tooltip);
    }
}

TEST(picker_listing_label_and_sort_key) {
    FixtureOptions o = slotFixture();
    // As Calc-U-59's modules: the description as the label, no tooltip, by menu-sort.
    o.listing.label = [](const machine::PeripheralDescriptor& d) { return "Described " + d.name; };
    o.listing.tooltip = [](const machine::PeripheralDescriptor&) { return std::nullopt; };
    o.listing.sortKey = [](const machine::PeripheralDescriptor& d) { return d.id == mt::kRomModule ? 1 : 2; };
    MediaFixture f(o);
    const auto l = labels(f, "slot-1");
    CHECK(l.size() == 9 && l[7] == "module:Described Test ROM module" && l[8] == "module:Described Test module");
    CHECK(!f.place("slot-1")->picker[7].tooltip);
}

TEST(file_of_another_version_not_listed) {
    MediaFixture f(onDot());
    const PlaceState* p = f.place("disk");
    CHECK(std::none_of(p->picker.begin(), p->picker.end(), [](const PickerEntry& e) { return e.label == "Old"; }));
    CHECK(f.state()->kindState("test-disk")->instances.size() == 2);
    CHECK(!f.ok("media.choose", choose("disk", "saved:Old.testdisk.yaml")));
}

TEST(unreadable_logged_once_per_start) {
    MediaFixture f(onDot());
    const auto lines = f.appLog.take();
    CHECK(std::count_if(lines.begin(), lines.end(), [](const std::string& l) {
              return l.find("Old.testdisk.yaml cannot be read: Its version is not known.") != std::string::npos;
          }) == 1);
    CHECK(f.ok("media.refresh"));
    CHECK(!hasLine(f.appLog.take(), "Old.testdisk.yaml"));
}

TEST(choose_writes_old_medium_first) {
    MediaFixture f(onDot());
    CHECK(f.ok("media.choose", choose("disk", "saved:Work.testdisk.yaml")));
    f.drive()->write("unsaved yet");
    f.call();   // within the half second: not written yet
    CHECK_EQ(field(f.saved("Work.testdisk.yaml"), "content"), std::string("w"));
    CHECK(f.ok("media.choose", choose("disk", "saved:Other.testdisk.yaml")));
    CHECK_EQ(field(f.saved("Work.testdisk.yaml"), "content"), std::string("unsaved yet"));
    CHECK_EQ(f.drive()->bytes(), std::string("o"));
}

TEST(holding_place_new_medium_in_at_once) {
    MediaFixture f(onDot());
    const auto generation = f.session->machineSession().generation();
    const auto ticks = f.machine()->tickCount();
    const CallId c = f.send("media.choose", choose("disk", "saved:Work.testdisk.yaml"));
    CHECK(f.done(c) && !f.session->busy());   // a plain command, no operation, no power cycle
    CHECK_EQ(f.drive()->bytes(), std::string("w"));
    CHECK(f.session->machineSession().generation() == generation && f.machine()->tickCount() == ticks);
}

TEST(module_slot_choice_is_a_replace_by_machine_control) {
    MediaFixture f(slotFixture());
    CHECK(f.done(f.load(header() + "slot-1: test-module\n")));
    const int unplugs = f.machine()->unplugCalls;
    CHECK(f.ok("media.choose", choose("slot-1", "saved:b.testmodule.yaml")));
    CHECK(f.module() && f.module()->bytes() == "b");
    CHECK_EQ(f.machine()->unplugCalls, unplugs + 1);   // one replace
    CHECK(f.machine()->operationsTold(startup::test::at({"slot-1"})) == 1);   // the power cycle of the slot
    CHECK(f.machine()->isKeyReady());
    const PlaceState* p = f.place("slot-1");
    CHECK(p->holds && p->holds->name == "B" && !p->holds->isTemplate);
}

TEST(unreadable_choice_leaves_place_empty_with_notice) {
    MediaFixture f(onDot());
    CHECK(f.ok("media.choose", choose("disk", "saved:Work.testdisk.yaml")));
    f.writeSaved("Other.testdisk.yaml", "garbage\n");   // after the picker was filled
    CHECK(f.ok("media.choose", choose("disk", "saved:Other.testdisk.yaml")));
    CHECK(!f.place("disk")->holds && !f.drive()->side());
    const auto n = f.notices();
    CHECK(hasLine(n, "The test disk “Other” cannot be read: It is not a test-disk file."));
}

// A module slot that no kind of medium
// fits, named by the listing, has a picker: the empty slot and the modules,
// by the listing's order; choosing one replaces the module.
TEST(picker_slot_without_media_listed_by_the_listing) {
    FixtureOptions o;
    o.listing.moduleSlots = {machine::PlaceName{"a"}};
    o.listing.label = [](const machine::PeripheralDescriptor& d) { return "Listed " + d.id.value; };
    o.model = "test-dot";
    MediaFixture f(o);
    const PlaceState* a = f.place("a");
    CHECK(a && a->slot && a->kind.empty());
    if (!a) return;
    CHECK(!a->picker.empty() && a->picker.front().group == PickerEntry::Group::Empty);
    bool modules = a->picker.size() > 1;
    for (std::size_t i = 1; i < a->picker.size(); ++i)
        modules = modules && a->picker[i].group == PickerEntry::Group::Module && a->picker[i].label.rfind("Listed ", 0) == 0;
    CHECK(modules);
    if (a->picker.size() < 2) return;
    const std::string entry = a->picker[1].id;
    CHECK(f.ok("media.choose", choose("a", entry)));
    CHECK(f.place("a")->holds.has_value());
    CHECK(f.ok("media.choose", choose("a", "")));   // the empty entry: a detach
    CHECK(!f.place("a")->holds);
    // Without the listing's slot, no place `a`.
    FixtureOptions plain;
    plain.model = "test-dot";
    MediaFixture g(plain);
    CHECK(!g.place("a"));
}

// A template's `insert-notice` is shown when the user puts it in (a choice,
// an open, a module slot once its plug is done); an instance saved from it
// keeps the text and shows nothing, nor does a preset.
namespace {
const char* const kNotice = "Run the setup program first.";
TestFile withNotice(TestFile t) {
    t.insertNotice = kNotice;
    return t;
}
} // namespace

TEST(insert_notice_shown_for_a_template_not_for_its_instance) {
    FixtureOptions o = onDot();
    o.prepare = [](auto&, auto& b) { b.write("disks/Setup.testdisk.yaml", withNotice(disk("Setup", "s")).text()); };
    MediaFixture f(o);
    f.notices();
    CHECK(f.ok("media.choose", choose("disk", "bundled:Setup.testdisk.yaml")));
    CHECK((f.notices() == std::vector<std::string>{kNotice}));
    CHECK(f.ok("media.name-and-save", Value::object({{"place", "disk"}, {"name", "Mine"}})));
    CHECK_EQ(field(f.saved("Mine.testdisk.yaml"), "insert-notice"), std::string(kNotice));   // kept
    CHECK(f.ok("media.eject", Value::object({{"place", "disk"}})));
    CHECK(f.ok("media.choose", choose("disk", "saved:Mine.testdisk.yaml")));
    CHECK(f.notices().empty());
    CHECK(f.ok("media.open-file", Value::object({{"name", "Mine.testdisk.yaml"}, {"path", f.saveRoot / "Mine.testdisk.yaml"},
                                                 {"place", "disk"}})));
    CHECK(f.notices().empty());
}

TEST(insert_notice_shown_for_an_opened_template_not_by_a_preset) {
    FixtureOptions o = onDot();
    o.prepare = [](auto& s, auto&) { s.write("Tpl.testdisk.yaml", withNotice(disk("Tpl", "t", true)).text()); };
    MediaFixture f(o);
    CHECK(f.done(f.load(header("test-dot") + "keys:\n  - test-disk: { name: Tpl }\n")));
    CHECK(f.notices().empty());
    CHECK(f.ok("media.eject", Value::object({{"place", "disk"}})));
    CHECK(f.ok("media.open-file", Value::object({{"name", "Tpl.testdisk.yaml"}, {"path", f.saveRoot / "Tpl.testdisk.yaml"},
                                                 {"place", "disk"}})));
    CHECK((f.notices() == std::vector<std::string>{kNotice}));
}

TEST(insert_notice_shown_once_the_module_is_plugged) {
    FixtureOptions o = slotFixture();
    const auto prepare = o.prepare;
    o.prepare = [prepare](auto& s, auto& b) {
        prepare(s, b);
        s.write("Init.testmodule.yaml", withNotice(moduleFile("Init", "i", true)).text());
    };
    MediaFixture f(o);
    CHECK(f.done(f.load(header() + "slot-1: test-module\n")));
    f.notices();
    CHECK(f.ok("media.choose", choose("slot-1", "saved:Init.testmodule.yaml")));
    CHECK(f.module() && f.module()->bytes() == "i");
    CHECK((f.notices() == std::vector<std::string>{kNotice}));
}
