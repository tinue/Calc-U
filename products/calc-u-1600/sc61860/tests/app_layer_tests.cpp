// The SC61860 models in the app layer as a GUI hosts it (App1403.hpp): the
// faceplates, their LCD layouts and colours against the generator and the
// core, the host keyboard map, the start on a model, its CE-140F, POWER
// switch and buzzer, and the Web part's requests. What the product's models
// share is tested in app/tests/. The session tests are skipped without roms/.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "App1403.hpp"
#include "Board/Board1401.hpp"
#include "Board/Board1403.hpp"
#include "Board/Sc61860Keyboard.hpp"
#include "Board/Sc61860Lcd.hpp"
#include "Faceplate1403Layout.hpp"
#include "Faceplates1403.hpp"
#include "LcdLayout1403.hpp"
#include "Product1403.hpp"
#include "Pump.hpp"
#include "Test1403.hpp"
#include "TestFrontend.hpp"
#include "TestHarness.hpp"
#include "Machine/Catalogue1403.hpp"
#include "app/Families.hpp"
#include "app/SharpChrome.hpp"
#include "app/SharpShellProduct.hpp"
#include "control/ControlState.hpp"
#include "media/HostDrive.hpp"
#include "media/MediaTopics.hpp"
#include "sessions/LibraryTopics.hpp"
#include "startup/StartupPart.hpp"
#include "testing/TempFolder.hpp"
#include "typing/TypingTopics.hpp"
#include "shell/ValueForms.hpp"

namespace {

namespace sessions = calcu::sessions;
namespace shell = calcu::shell;
using sessions::Value;

using c1403::test::kNoRoms;
using c1403::test::romsPresent;

// The app session as a GUI hosts it, on the test's own wall time; the
// settings set before the start (`model`: [startup] model), no startup
// preset, the Web part among the host's parts; `hostFolders`: the host hands over folders;
// `audioSink`: the host offers one.
struct Rig {
    calcu::pacing::WallTime now{std::chrono::hours(1)};
    sessions::test::TestFrontend fe;
    c1403::test::App1403 host;
    sessions::ListenerId me = 0;

    explicit Rig(const std::string& model = c1403::kPc1403H, bool hostFolders = false, bool audioSink = false)
        : host(model, hostFolders, /*startupPresets=*/false, hostSetup()) {
        sessions::HostServices services;
        if (audioSink) services.offered.insert(sessions::HostService::AudioSink);
        me = session().listen(fe, services);
        send(sessions::kStartCommand);
    }
    calcu::shell::HostSessionSetup hostSetup() {
        calcu::shell::HostSessionSetup h;
        h.clock = [this] { return now += std::chrono::milliseconds(1); };
        h.jitterSeed = 1403u;
        return h;
    }
    sessions::AppSession& session() { return *host.app.session; }
    calcu::machine::Machine* machine() { return session().machineSession().machine(); }
    template <class F> bool until(F cond, std::chrono::milliseconds limit = std::chrono::seconds(60)) {
        return calcu::testing::pumpUntil(session(), now, cond, limit);
    }
    sessions::ReplyMessage send(const sessions::CommandName& name, Value args = Value::object({})) {
        const auto id = session().send(me, sessions::Command{name, std::move(args)});
        until([&] { return fe.reply(id) != nullptr; });
        until([this] { return machine() && !session().context().busy(); });
        if (const auto* r = fe.reply(id)) return *r;
        return sessions::ReplyMessage{id, false, "no reply", nullptr};
    }
    sessions::ReplyMessage ask(const char* request, Value args = Value::object({})) {
        const auto id = session().ask(me, sessions::Request{sessions::RequestName{request}, std::move(args)});
        until([&] { return fe.reply(id) != nullptr; });
        if (const auto* r = fe.reply(id)) return *r;
        return sessions::ReplyMessage{id, false, "no reply", nullptr};
    }
    const calcu::control::ControlState* controlState() {
        return fe.state<calcu::control::ControlState>(calcu::control::kControlStateTopic);
    }
    std::string model() { return machine() ? machine()->descriptor().model.value : std::string(); }
};

std::string text(const Value* v) { return v && v->string() ? *v->string() : std::string(); }

} // namespace

// A GUI switches to every model of the family and back to the PC-1500A.
TEST(app1403_gui_draws_every_model) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r;
    CHECK_EQ(r.model(), std::string("PC-1403H"));
    for (const char* model : {"PC-1403", "PC-1401", "PC-1402", "PC-1421", "PC-1360", "PC-1261", "PC-1460", "PC-1350", "PC-1350J", "PC-1500A", "PC-1403H"}) {
        CHECK(r.send(sessions::CommandName{"model"}, Value::object({{"name", model}})).done);
        CHECK_EQ(r.model(), std::string(model));
    }
}

// [startup] model PC-1403: the PC-1403 starts, without a notice.
TEST(app1403_startup_pc1403_starts_the_pc1403) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r("PC-1403");
    CHECK_EQ(r.model(), std::string("PC-1403"));
    CHECK(r.fe.noticeSentences().empty());
}

TEST(app1403_chrome) {
    const shell::Chrome& c = cu1600::sharpChrome();
    // Each glass's LCD colours are the generator's palette of it; the glass is clear.
    const auto of = [](c1403::faceplate::Rgba a) { return shell::Colour{a.r, a.g, a.b, a.a}; };
    for (const auto& [names, lcd] : {std::pair{c1403::lcd::kPc1403Colours, &c1403::faceplate::pc1403Lcd()},
                                     std::pair{c1403::lcd::kPc1401Colours, &c1403::faceplate::pc1401Lcd()},
                                     std::pair{c1403::lcd::kPc1360Colours, &c1403::faceplate::pc1360Lcd()}}) {
        CHECK(c.light.named(names.ink) == of(lcd->palette.dotOn));
        CHECK_EQ(c.light.named(names.glass).a, 0);
    }
    // The usable width: the letter-key pitch of the PC-1600's limit (37.05)
    // on the faceplate whose letter keys lie closest, the PC-1360's.
    double usable = 0;
    for (const auto* lay : {&c1403::faceplate::pc1403Layout(), &c1403::faceplate::pc1401Layout(),
                            &c1403::faceplate::pc1360Layout()}) {
        const int q = shell::keyIndex(*lay, "q"), rr = shell::keyIndex(*lay, "r");
        CHECK(q >= 0 && rr >= 0);
        if (q < 0 || rr < 0) continue;
        const double pitch = (lay->keys[rr].x - lay->keys[q].x) / 3;
        usable = std::max(usable, lay->imageWidth * 37.05 / pitch);
    }
    CHECK(std::abs(usable - c.sizes.faceplateUsableWidth) < 1);
    CHECK(c.sizes.panelsMinHeight > 0 && c.sizes.panelsMinWidth == 0);
}

// The hit map of the faceplate (its keys are the layout's, which are the
// core's: faceplate1403_keys_are_the_core_keys): the display is the LCD.
TEST(app1403_hit_map_of_the_faceplate) {
    const shell::HitMap m = cu1600::faceplateHitMap(calcu::machine::ModelId{"PC-1403H"});
    CHECK(m.display.has_value());
    CHECK(m.distance == cu1600::kFaceplateHitDistance);
    // The PC-1403 shares the PC-1403H's table, the PC-1402 the PC-1401's,
    // each with its own art; the other family's model has none here.
    CHECK(c1403::faceplateLayout(calcu::machine::ModelId{"PC-1403"}) == &c1403::faceplate::pc1403Layout());
    CHECK(c1403::faceplateLayout(calcu::machine::ModelId{"PC-1401"}) == &c1403::faceplate::pc1401Layout());
    CHECK(c1403::faceplateLayout(calcu::machine::ModelId{"PC-1402"}) == &c1403::faceplate::pc1401Layout());
    CHECK_EQ(std::string(c1403::faceplateArt(calcu::machine::ModelId{"PC-1402"})), std::string("pc1402.webp"));
    CHECK_EQ(std::string(c1403::faceplateArt(calcu::machine::ModelId{"PC-1403H"})), std::string("pc1403h.webp"));
    CHECK(c1403::faceplateArt(calcu::machine::ModelId{"PC-1500"}) == nullptr);
    CHECK(c1403::faceplateLayout(calcu::machine::ModelId{"PC-1500"}) == nullptr);
    // The product's: by model, over both families.
    CHECK(&cu1600::faceplateLayout(calcu::machine::ModelId{"PC-1360"}) == &c1403::faceplate::pc1360Layout());
    CHECK_EQ(std::string(cu1600::faceplateArt(calcu::machine::ModelId{"PC-1360"})), std::string("pc1360.webp"));
    CHECK(&cu1600::faceplateLayout(calcu::machine::ModelId{"PC-1350J"}) == &c1403::faceplate::pc1350jLayout());
    CHECK_EQ(std::string(cu1600::faceplateArt(calcu::machine::ModelId{"PC-1350J"})), std::string("pc1350jp.webp"));
    CHECK_EQ(std::string(cu1600::faceplateArt(calcu::machine::ModelId{"PC-1500A"})), std::string("pc1500A.webp"));
    CHECK(&cu1600::lcdLayout(calcu::machine::ModelId{"PC-1401"}) == c1403::lcd::layoutFor(calcu::machine::ModelId{"PC-1401"}));
}

// The LCD layout of each layout group: one indicator per core indicator, in
// the generator's boxes, each cut from the glass's segments' art; the dots
// centred where the generator draws them.
TEST(app1403_lcd_layout_is_the_generators) {
    struct Group {
        const shell::DotMatrixLayout& l;
        const calcu::shell::FaceplateLayout& art;
        const c1403::faceplate::Lcd& lcd;
        const c1403::Sc61860Lcd::Panel& panel;
        const char* other;   // the group's other model
    };
    for (const Group& g : {Group{*c1403::lcd::layoutFor(calcu::machine::ModelId{"PC-1403"}), c1403::faceplate::pc1403Layout(),
                               c1403::faceplate::pc1403Lcd(), c1403::Sc61860Lcd::pc1403(), "PC-1403H"},
                         Group{*c1403::lcd::layoutFor(calcu::machine::ModelId{"PC-1401"}), c1403::faceplate::pc1401Layout(),
                               c1403::faceplate::pc1401Lcd(), c1403::Sc61860Lcd::pc1401(), "PC-1402"},
                         Group{*c1403::lcd::layoutFor(calcu::machine::ModelId{"PC-1421"}), c1403::faceplate::pc1421Layout(),
                               c1403::faceplate::pc1421Lcd(), c1403::Sc61860Lcd::pc1421(), "PC-1421"},
                         Group{*c1403::lcd::layoutFor(calcu::machine::ModelId{"PC-1261"}), c1403::faceplate::pc1261Layout(),
                               c1403::faceplate::pc1261Lcd(), c1403::Sc61860Lcd::pc1261(), "PC-1261"}}) {
        const shell::DotMatrixLayout& l = g.l;
        const auto& art = g.art;
        const auto& lcd = g.lcd;
        CHECK(l.width == art.lcdRect.w && l.height == art.lcdRect.h);
        std::set<std::string> names;
        CHECK(l.art == lcd.art.file && l.artScale == lcd.art.scale && l.artScale > 0);
        for (const auto& i : l.indicators) {
            CHECK_EQ(i.names.size(), std::size_t{1});
            if (i.names.empty()) continue;
            names.insert(i.names[0]);
            CHECK(i.style == shell::DotMatrixIndicator::Style::Art);
            CHECK(i.x >= 0 && i.y >= 0 && i.x + i.w <= l.width && i.y + i.h <= l.height);
            if (i.names[0] == "KANA") CHECK(i.caption == "カナ");
        }
        std::set<std::string> core;
        for (const auto& ind : c1403::Sc61860Lcd::descriptor(g.panel).indicators) core.insert(ind.name);
        if (g.panel.lines == 2)   // the PC-1261's slide switch shows its mode, not the glass
            for (const char* mode : {"RUN", "PRO", "RSV"}) CHECK_EQ(core.erase(mode), std::size_t{1});
        CHECK(names == core);
        // The first dot's centre, in art units, as the generator draws it.
        const double cx = art.lcdRect.x + l.dots.x + 0.5 * l.dots.pitchX;
        const double cy = art.lcdRect.y + l.dots.y + 0.5 * l.dots.pitchY;
        CHECK(std::abs(cx - (lcd.dots.x0 + lcd.dots.dotW / 2)) < 1e-9);
        CHECK(std::abs(cy - (lcd.dots.y0 + lcd.dots.dotH / 2)) < 1e-9);
        CHECK(l.dots.cellColumns == 5 && l.dots.cellStride == lcd.dots.cellStride);
        CHECK_EQ(l.dots.w, ((lcd.dots.cells - 1) * lcd.dots.cellStride + 5) * l.dots.pitchX);
        CHECK(c1403::lcd::layoutFor(calcu::machine::ModelId{g.other}) == &l);
        const Value v = shell::toValue(l);
        const Value* inds = v.find("indicators");
        CHECK(inds && inds->elements() && !inds->elements()->empty());
        CHECK(v.find("art") && v.find("art")->string() && *v.find("art")->string() == lcd.art.file);
    }
    CHECK_EQ(c1403::faceplate::pc1403Lcd().dots.cells, 24);
    CHECK_EQ(c1403::faceplate::pc1401Lcd().dots.cells, 16);
    CHECK(c1403::lcd::layoutFor(calcu::machine::ModelId{"PC-1500"}) == nullptr);
}

TEST(app1403_keyboard_map) {
    c1403::Typing1403 typing;
    const calcu::typing::KeyboardMap* map = typing.keyboardMap(calcu::machine::ModelId{"PC-1403H"});
    CHECK(map != nullptr);
    if (!map) return;
    using calcu::typing::NamedKey;
    const auto keys = [&](NamedKey named, char32_t produced = 0, bool shift = false) {
        calcu::typing::HostKeyEvent e;
        e.physical = "k";
        e.named = named;
        e.produced = produced;
        e.mods.shift = shift;
        std::string out;
        if (const auto m = map->map(e)) {
            for (const auto& p : m->presses) out += (out.empty() ? "" : " ") + p.key.value;
            if (m->held) out += " (held)";
        }
        return out;
    };
    CHECK_EQ(keys(NamedKey::Return), std::string("enter (held)"));
    CHECK_EQ(keys(NamedKey::Up), std::string("up (held)"));
    CHECK_EQ(keys(NamedKey::Backspace), std::string("left (held)"));
    CHECK_EQ(keys(NamedKey::Escape), std::string("brk (held)"));
    CHECK_EQ(keys(NamedKey::Delete), std::string("cce (held)"));
    CHECK_EQ(keys(NamedKey::Tab), std::string("basic (held)"));
    CHECK_EQ(keys(NamedKey::None, U'a'), std::string("a (held)"));
    CHECK_EQ(keys(NamedKey::None, U'Q'), std::string("q (held)"));
    CHECK_EQ(keys(NamedKey::None, U'7'), std::string("7 (held)"));
    CHECK_EQ(keys(NamedKey::None, U'+'), std::string("plus (held)"));
    CHECK_EQ(keys(NamedKey::None, U'"'), std::string("shift w"));
    CHECK_EQ(keys(NamedKey::F1), std::string());
    // A command modifier never types.
    calcu::typing::HostKeyEvent cmd;
    cmd.produced = U'a';
    cmd.mods.macHost = true;
    cmd.mods.command = true;
    CHECK(!map->map(cmd));
    CHECK_EQ(keys(NamedKey::None, U'√'), std::string("sqrt (held)"));
    CHECK_EQ(keys(NamedKey::None, U'π'), std::string("shift exp"));
    CHECK_EQ(keys(NamedKey::End), std::string("sml (held)"));
    // Every key a model's map presses, and every key its profile types a
    // character with, is one of its core keys; the PC-1401 has no SML, and
    // its profile counts in its clock's ticks.
    struct Model {
        const char* id;
        const c1403::Sc61860Keyboard::Matrix& keys;
        calcu::machine::TickRate rate;
    };
    for (const Model& m : {Model{"PC-1403H", c1403::Sc61860Keyboard::pc1403(), c1403::modelOf(c1403::kPc1403H)->cyclesPerSecond},
                           Model{"PC-1402", c1403::Sc61860Keyboard::pc1401(), c1403::modelOf(c1403::kPc1402)->cyclesPerSecond},
                           Model{"PC-1421", c1403::Sc61860Keyboard::pc1421(), c1403::modelOf(c1403::kPc1421)->cyclesPerSecond},
                           Model{"PC-1261", c1403::Sc61860Keyboard::pc1261(), c1403::modelOf(c1403::kPc1261)->cyclesPerSecond},
                           Model{"PC-1460", c1403::Sc61860Keyboard::pc1460(), c1403::modelOf(c1403::kPc1460)->cyclesPerSecond},
                           Model{"PC-1360", c1403::Sc61860Keyboard::pc1360(), c1403::modelOf(c1403::kPc1360)->cyclesPerSecond},
                           Model{"PC-1350", c1403::Sc61860Keyboard::pc1350(), c1403::modelOf(c1403::kPc1350)->cyclesPerSecond},
                           Model{"PC-1350J", c1403::Sc61860Keyboard::pc1350(), c1403::modelOf(c1403::kPc1350J)->cyclesPerSecond}}) {
        const calcu::machine::ModelId model{m.id};
        const calcu::typing::KeyboardMap* km = typing.keyboardMap(model);
        const calcu::typing::TypingProfile* profile = typing.profile(model);
        CHECK(km && profile);
        if (!km || !profile) continue;
        CHECK_EQ(profile->minHold, calcu::typing::ticksOf(0.060, m.rate));
        const std::set<std::string> core = c1403::test::coreKeys(m.keys);
        for (NamedKey k : {NamedKey::Return, NamedKey::Up, NamedKey::Down, NamedKey::Left, NamedKey::Right,
                           NamedKey::Backspace, NamedKey::Delete, NamedKey::Insert, NamedKey::Home, NamedKey::Tab,
                           NamedKey::End, NamedKey::PageUp, NamedKey::PageDown, NamedKey::Escape})
            for (bool shift : {false, true}) {
                calcu::typing::HostKeyEvent e;
                e.named = k;
                e.mods.shift = shift;
                if (const auto mapped = km->map(e))
                    for (const auto& p : mapped->presses) CHECK(core.count(p.key.value) == 1);
            }
        for (char32_t c = U' '; c <= U'~'; ++c)
            if (const auto presses = profile->charKeys(c, nullptr))
                for (const auto& p : *presses) CHECK(core.count(p.key.value) == 1);
    }
    calcu::typing::HostKeyEvent end;
    end.named = NamedKey::End;
    CHECK(!typing.keyboardMap(calcu::machine::ModelId{"PC-1401"})->map(end));
    // The PC-1403H has no INS, DEL or CLS: Insert and Home type nothing.
    CHECK_EQ(keys(NamedKey::Insert), std::string());
    CHECK_EQ(keys(NamedKey::Home), std::string());
    // The PC-1360's own keys: MODE, INS, DEL, CLS and CA, and its own shifted
    // characters.
    map = typing.keyboardMap(calcu::machine::ModelId{"PC-1360"});
    CHECK(map != nullptr);
    if (!map) return;
    CHECK_EQ(keys(NamedKey::Tab), std::string("mode (held)"));
    CHECK_EQ(keys(NamedKey::Insert), std::string("ins (held)"));
    CHECK_EQ(keys(NamedKey::Delete), std::string("del (held)"));
    CHECK_EQ(keys(NamedKey::Delete, 0, true), std::string("del (held)"));
    CHECK_EQ(keys(NamedKey::Home), std::string("cls (held)"));
    CHECK_EQ(keys(NamedKey::Home, 0, true), std::string("shift cls"));
    CHECK_EQ(keys(NamedKey::End), std::string("sml (held)"));
    CHECK_EQ(keys(NamedKey::Backspace), std::string("left (held)"));
    CHECK_EQ(keys(NamedKey::None, U':'), std::string("colon (held)"));
    CHECK_EQ(keys(NamedKey::None, U';'), std::string("semicolon (held)"));
    CHECK_EQ(keys(NamedKey::None, U'@'), std::string("shift p"));
    CHECK_EQ(keys(NamedKey::None, U'<'), std::string("shift lpar"));
    CHECK_EQ(keys(NamedKey::None, U'π'), std::string("shift i"));
    CHECK_EQ(keys(NamedKey::Tab, 0, true), std::string("mode (held)"));
    // The PC-1261's slide switch: Tab MODE, Shift+Tab SHIFT, MODE.
    map = typing.keyboardMap(calcu::machine::ModelId{"PC-1261"});
    CHECK(map != nullptr);
    if (!map) return;
    CHECK_EQ(keys(NamedKey::Tab), std::string("mode (held)"));
    CHECK_EQ(keys(NamedKey::Tab, 0, true), std::string("shift mode"));
}

TEST(app1403_web_part_requests) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r;
    const sessions::ReplyMessage f = r.ask("c1600.faceplate-map", Value::object({{"model", "PC-1403H"}}));
    CHECK(f.done && f.result);
    if (f.done && f.result) {
        const Value v = f.result->toValue();
        CHECK_EQ(text(v.find("model")), std::string("PC-1403H"));
        CHECK(v.find("lcd") != nullptr && v.find("keys") != nullptr);
    }
    const sessions::ReplyMessage small = r.ask("c1600.faceplate-map", Value::object({{"model", "PC-1403"}}));
    CHECK(small.done && small.result && text(small.result->toValue().find("model")) == "PC-1403");
    CHECK(!r.ask("c1600.faceplate-map", Value::object({{"model", "PC-1262"}})).done);
}

// Both families have module slots: a picker lists the media of its own model
// only, the PC-1360's RAM cards or the PC-1600's modules.
TEST(app1403_slot_pickers_list_their_models_media) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1360), c1403::test::kNoPc1360Roms);
    Rig r(c1403::kPc1360);
    const auto labels = [&r](const std::string& place) {
        std::set<std::string> out;
        const auto media = r.host.part->mediaPart().state(r.session().context());   // held while it is read
        for (const auto& p : media->places)
            if (p.place == place)
                for (const auto& e : p.picker) out.insert(e.label);
        return out;
    };
    for (const char* slot : {"slot-1", "slot-2"}) {
        const auto cards = labels(slot);
        CHECK(cards.count("RAM card 32 KB") == 1);
        CHECK(cards.count("CE-1600M") == 0 && cards.count("CE-161") == 0);
    }
    CHECK(r.send(sessions::CommandName{"model"}, Value::object({{"name", "PC-1600"}})).done);
    if (r.model() != "PC-1600") return;
    const auto modules = labels("slot-1");
    CHECK(modules.count("CE-1600M") == 1);
    CHECK(modules.count("RAM card 32 KB") == 0);
}

// The CE-140F and the host drive together: the CE-140F's Y: takes no disk
// while the folder is Y:, the reason in the control state, and its lamp
// lights for the folder; Unmount frees it.
TEST(app1403_y_is_the_host_drive) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    calcu::testing::TempFolder folder("c1403-app-y-host");
    Rig r(c1403::kPc1403H, true);
    const auto y = [&r]() -> std::optional<calcu::control::Availability> {
        if (const auto* cs = r.controlState())
            for (const auto& e : cs->mediaPlaces)
                if (e.id.value == "floppy-y") return e.insert;
        return std::nullopt;
    };
    CHECK(r.send(calcu::startup::kAttachCommand, Value::object({{"place", "disk-drive"}, {"peripheral", "CE-140F"}})).done);
    CHECK(r.until([&] { return y() && y()->now; }));
    CHECK(r.send(calcu::media::kMountHostDriveCommand, Value::object({{"dir", folder.str()}})).done);
    CHECK(r.until([&] { return y() && !y()->now; }));
    CHECK(y() && y()->reason == c1403::kYIsTheHostDrive);
    // Y:'s lamp is the letter's: FILES "Y:" lights it (the typing runs
    // inside the send, so the lamp is looked for in what arrived meanwhile).
    const auto key = [&r](const char* names) {
        r.send(calcu::typing::kKey, Value::object({{"names", names}}));
        calcu::testing::pumpFor(r.session(), r.now, std::chrono::seconds(2));
    };
    const auto yLitSince = [&r](std::size_t mark) {
        for (const auto& m : r.fe.since(mark))
            if (const auto* s = std::get_if<sessions::StateMessage>(&m); s && s->topic == calcu::media::kMediaActivityTopic)
                if (const auto* a = sessions::payloadAs<calcu::media::MediaActivity>(s->state);
                    a && std::find(a->active.begin(), a->active.end(), "floppy-y") != a->active.end())
                    return true;
        return false;
    };
    CHECK(r.send(sessions::CommandName{"cold-boot"}).done);
    calcu::testing::pumpFor(r.session(), r.now, std::chrono::seconds(3));
    key("enter");   // MEMORY ALL CLEAR
    bool seen = false;
    for (int tries = 0; tries < 3 && !seen; ++tries) {   // the mode key until RUN takes the command
        const std::size_t mark = r.fe.log.size();
        r.send(calcu::typing::kType, Value::object({{"text", "FILES \"Y:\""}}));
        calcu::testing::pumpFor(r.session(), r.now, std::chrono::seconds(2));
        seen = yLitSince(mark);
        if (!seen) {
            key("cce");
            key("basic");
        }
    }
    CHECK(seen);
    CHECK(r.send(calcu::media::kMountHostDriveCommand, Value::object({{"dir", ""}})).done);
    CHECK(r.until([&] { return y() && y()->now; }));
}

// The POWER switch as a GUI sets it: `set-control` without a peripheral, the
// position in the control state's machineControls; the faceplate's switch
// names the same control.
TEST(app1403_power_switch_set_control) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r;
    const auto power = [&r]() -> std::optional<calcu::peripherals::ControlInfo> {
        const auto* cs = r.controlState();
        if (!cs || cs->machineControls.size() != 1) return std::nullopt;
        return cs->machineControls[0];
    };
    CHECK(power() && power()->id.value == "power" && power()->on && power()->label == "POWER" &&
          power()->form == calcu::machine::ControlForm::Switch);
    const sessions::CommandName set{"set-control"};
    CHECK(r.send(set, Value::object({{"control", "power"}, {"on", false}})).done);
    CHECK(r.until([&] { return power() && !power()->on; }));
    const Value form = r.controlState()->toValue();
    const Value* own = form.find("machineControls");
    CHECK(own && own->elements() && own->elements()->size() == 1 &&
          text(own->elements()->front().find("id")) == "power");
    CHECK(r.send(set, Value::object({{"control", "POWER"}, {"on", true}})).done);   // any case
    CHECK(r.until([&] { return power() && power()->on; }));
    const sessions::ReplyMessage none = r.send(set, Value::object({{"control", "lamp"}, {"on", true}}));
    CHECK(!none.done);
    CHECK_EQ(none.reason, std::string("The PC-1403H has no control lamp."));
    const auto& lay = c1403::faceplate::pc1403Layout();
    CHECK(lay.switchCount == 1 && std::string(lay.switches[0].name) == "power");
}

// The PC-1261's slide switch: the control `slide`, moved by `set-control` to
// a position or a step on, by the keys of its positions, and at OFF one with
// `power`.
TEST(app1403_slide_switch_set_control) {
    SKIP_UNLESS(c1403::test::romsFor(c1403::kPc1261), c1403::test::kNoPc1261Roms);
    Rig r(c1403::kPc1261);
    const auto state = [&r]() -> std::string {   // the slide's position, and `power`'s
        const auto* cs = r.controlState();
        if (!cs || cs->machineControls.size() != 2) return {};
        const auto& own = cs->machineControls;
        return own[1].id.value + " " + calcu::peripherals::positionOf(own[1]) + ", " + own[0].id.value + " " +
               calcu::peripherals::positionOf(own[0]);
    };
    const sessions::CommandName set{"set-control"};
    const auto after = [&](const char* control, const char* position) {
        const std::string was = state();
        CHECK(r.send(set, Value::object({{"control", control}, {"position", position}})).done);
        r.until([&] { return state() != was; });
        return state();
    };
    CHECK_EQ(state(), std::string("slide run, power on"));
    CHECK_EQ(after("slide", "step"), std::string("slide pro, power on"));
    CHECK_EQ(after("slide", "step"), std::string("slide rsv, power on"));
    CHECK_EQ(after("slide", "step"), std::string("slide pro, power on"));
    CHECK_EQ(after("SLIDE", "off"), std::string("slide off, power off"));
    CHECK_EQ(after("slide", "step"), std::string("slide run, power on"));
    CHECK_EQ(after("slide", "rsv"), std::string("slide rsv, power on"));
    CHECK_EQ(after("power", "off"), std::string("slide off, power off"));
    CHECK_EQ(after("power", "on"), std::string("slide rsv, power on"));   // where it was
    const Value form = r.controlState()->toValue();
    const Value* own = form.find("machineControls");
    CHECK(own && own->elements() && own->elements()->size() == 2);
    if (!own || !own->elements() || own->elements()->size() != 2) return;
    const Value& slide = own->elements()->back();
    CHECK(text(slide.find("form")) == "slide" && text(slide.find("position")) == "rsv");
    CHECK(slide.find("positions") && slide.find("positions")->elements() && slide.find("positions")->elements()->size() == 4);
    CHECK_EQ(r.send(set, Value::object({{"control", "slide"}, {"position", "cal"}})).reason,
             std::string("The control slide of the PC-1261 has no position cal."));
    CHECK_EQ(r.send(set, Value::object({{"control", "slide"}, {"on", true}})).reason,
             std::string("The control slide of the PC-1261 takes a position: off, run, pro, rsv."));
}

#ifdef CALCU_WEB_TEST_AIDS
// The Web tests' `c1600.display-text`: the display read with the ROM
// set's font.
TEST(app1403_web_part_display_text) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r;
    std::string rows;
    const bool asked = r.until([&] {
        const sessions::ReplyMessage d = r.ask("c1600.display-text");
        if (!d.done || !d.result) return false;
        const Value v = d.result->toValue();
        rows = text(v.find("text"));
        return rows.find("MEMORY ALL CLEAR O.K.?") != std::string::npos;
    });
    CHECK(asked);
}
#endif

// BEEP through the audio sink at regular speed, at 48 000 samples per
// second; at full speed nothing is heard.
TEST(app1403_buzzer_heard_at_regular_speed_only) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r(c1403::kPc1403H, false, true);
    CHECK(r.machine() != nullptr);
    auto key = [&](const char* k) {
        r.send(sessions::kKeyDownCommand, Value::object({{"key", k}}));
        calcu::testing::pumpFor(r.session(), r.now, std::chrono::milliseconds(100));
        r.send(sessions::kKeyUpCommand, Value::object({{"key", k}}));
        calcu::testing::pumpFor(r.session(), r.now, std::chrono::milliseconds(300));
    };
    auto typeBeep = [&] {
        for (const char* k : {"b", "e", "e", "p", "1", "enter"}) key(k);
        calcu::testing::pumpFor(r.session(), r.now, std::chrono::seconds(1));
    };
    key("enter");   // MEMORY ALL CLEAR O.K.?
    key("basic");   // RUN
    std::size_t mark = r.fe.log.size();
    typeBeep();
    bool started = false;
    for (const auto& m : r.fe.since(mark))
        if (const auto* s = std::get_if<sessions::SoundStart>(&m)) started = s->sampleRate == 48000;
    CHECK(started);
    CHECK(r.fe.loudestSound(mark) > 5000);

    r.send(sessions::kSpeedCommand, Value::object({{"full", true}}));
    mark = r.fe.log.size();
    typeBeep();
    CHECK(r.fe.loudestSound(mark) == 0);
}
