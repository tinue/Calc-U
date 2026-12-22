// Calc-U-1403's app layer as a GUI hosts it (app/AppPart1403 on the
// library's app session): the models it draws (the PC-1403H and the
// PC-1403, each with its faceplate), the startup setting that names the PC-1403, the
// shell product and its Help item, the chrome, the faceplate's hit map and
// LCD layout against the core's keys and indicators, the host keyboard map
// and the Web part's requests. The session tests are skipped without roms/.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "AppPart1403.hpp"
#include "Board/Board1401.hpp"
#include "Board/Board1403.hpp"
#include "Board/Sc61860Keyboard.hpp"
#include "Board/Sc61860Lcd.hpp"
#include "Chrome1403.hpp"
#include "Faceplate1403Layout.hpp"
#include "LcdLayout1403.hpp"
#include "Product1403.hpp"
#include "Pump.hpp"
#include "ShellProduct1403.hpp"
#include "Test1403.hpp"
#include "TestFrontend.hpp"
#include "TestHarness.hpp"
#include "WebPart1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "control/ControlState.hpp"
#include "media/HostDrive.hpp"
#include "media/MediaTopics.hpp"
#include "presets/BundleFile.hpp"
#include "presets/Source.hpp"
#include "sessions/LibraryTopics.hpp"
#include "startup/StartupPart.hpp"
#include "testing/TempFolder.hpp"
#include "typing/TypingTopics.hpp"
#include "shell/MenuModel.hpp"
#include "shell/ValueForms.hpp"

namespace {

namespace sessions = calcu::sessions;
namespace shell = calcu::shell;
using sessions::Value;

using c1403::test::kNoRoms;
using c1403::test::romsPresent;

// The app session as a GUI hosts it, on the test's own wall time; the
// settings set before the start (`model`: [startup] model), the Web part
// among the host's parts; `hostFolders`: the host hands over folders;
// `audioSink`: the host offers one.
struct Rig {
    calcu::settings::SettingsFile settings = calcu::settings::SettingsFile::defaultsOnly(c1403::settingsDecl());
    std::unique_ptr<calcu::settings::Paths> paths;
    calcu::pacing::WallTime now{std::chrono::hours(1)};
    sessions::test::TestFrontend fe;
    c1403::WebPart1403 web;
    sessions::ProductSession<c1403::AppPart1403> app;
    sessions::ListenerId me = 0;

    explicit Rig(const std::string& model = "", bool hostFolders = false, bool audioSink = false) {
        if (!model.empty()) settings.set("startup", "model", model);
        calcu::settings::HostDirs dirs;
        dirs.frontend = calcu::settings::FrontendKind::Given;
        paths = std::make_unique<calcu::settings::Paths>(settings, dirs);
        c1403::AppSetup1403 s;
        // As the GUIs: over their models, without the harness's (whose ROMs may be missing).
        s.roms = c1403::lookUpRoms(calcu::roms::DirectoryBundle("roms"));
        s.settings = &settings;
        s.paths = paths.get();
        s.examplesFolder = "examples";
        s.cardsFolder = c1403::test::kCardsDir;
        s.hostFolders = hostFolders;
        calcu::shell::HostSessionSetup host;
        host.clock = [this] { return now += std::chrono::milliseconds(1); };
        host.jitterSeed = 1403u;
        host.after = {&web};
        app = c1403::make1403Session(std::move(s), std::move(host));
        web.bind(*app.part);
        sessions::HostServices services;
        if (audioSink) services.offered.insert(sessions::HostService::AudioSink);
        me = session().listen(fe, services);
        send(sessions::kStartCommand);
    }
    ~Rig() {
        if (app.session) session().close();
    }
    sessions::AppSession& session() { return *app.session; }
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

// A GUI lists, starts and switches to every model: each has its faceplate.
TEST(app1403_gui_draws_every_model) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r;
    CHECK_EQ(r.model(), std::string("PC-1403H"));
    const auto* cs = r.controlState();
    CHECK(cs != nullptr);
    if (cs) {
        std::vector<std::string> ids;
        for (const auto& m : cs->models) ids.push_back(m.id.value);
        CHECK((ids == std::vector<std::string>{"PC-1403H", "PC-1403", "PC-1401", "PC-1402", "PC-1360"}));
    }
    for (const char* model : {"PC-1403", "PC-1401", "PC-1402", "PC-1360"}) {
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

TEST(app1403_shell_product) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    const shell::ShellProduct p = c1403::shellProduct("0.1.0", "test");
    Rig r;
    const auto* cs = r.controlState();
    CHECK(cs != nullptr);
    if (!cs) return;
    const auto problems = shell::checkShellProduct(p, cs->toValue());
    for (const auto& s : problems) std::fprintf(stderr, "  %s\n", s.c_str());
    CHECK(problems.empty());
    std::vector<std::string> items;   // the host drive's, there where the host hands over a folder
    for (const auto& i : p.items) items.push_back(i.label);
    CHECK(items == (std::vector<std::string>{"Host Drive…", "Unmount"}));
    CHECK(p.mobileBarMedia == std::set<std::string>{"floppy-disk"});   // the CE-140F's drives stay on a phone's bar
    CHECK(p.mediaPlaceLabels.at("floppy") == "X:" && p.mediaPlaceLabels.at("floppy-y") == "Y:");
    CHECK(p.helpUrl.empty());
    CHECK_EQ(p.presetFilter, std::string("Presets (*.pc1403h *.pc1403 *.pc1401 *.pc1402 *.pc1360)"));
    // The PC-1360's RAM cards: module slots with their Name & Save buttons.
    CHECK(p.moduleSlotPinOuts == std::set<std::string>{"ram-card"});
    CHECK(p.nameAndSave.slotButtons);
    CHECK_EQ(shell::nameAndSavePrompt(p, "slot-2"), std::string("Card name:"));
    // No help: Help is there, disabled, with its reason.
    shell::ShellInputs in;
    in.controlState = cs->toValue();
    const auto ms = shell::menus(in, p, shell::Traits{});
    const shell::MenuItem* help = shell::findItem(ms, shell::actions::kHelp);
    CHECK(help != nullptr && !help->enabled && help->reason == shell::kNoHelpYet);
    const shell::AboutModel a = shell::about(p);
    CHECK_EQ(a.name, std::string("Calc-U-1403"));
    CHECK_EQ(a.version, std::string("Version 0.1.0 (test)"));
    // The Web shows its keys only, Qt every family key.
    CHECK(c1403::settingsSpec(true).sections.size() > c1403::settingsSpec(false).sections.size());
    // The program loader's files: File has Load Program… (More too), the
    // presets' uploads take the files a preset names.
    CHECK(p.programSuffixes.has_value());
    if (p.programSuffixes) {
        CHECK(*p.programSuffixes == (std::vector<std::string>{".bas", ".tap", ".img", ".bin", ".asm"}));
    }
    CHECK_EQ(p.presetUploads, std::string(".pc1403h,.pc1403,.pc1401,.pc1402,.pc1360,.bas,.tap,.img,.bin,.yaml"));
    const shell::MenuItem* item = shell::findItem(ms, shell::actions::kLoadProgram);
    CHECK(item != nullptr && item->enabled);
}

// The settings declare the folders File ▸ Load Program… and Host Drive…
// start in, beside Load Preset…'s.
TEST(app1403_program_folders) {
    std::set<std::string> folders;
    for (const calcu::settings::KeyDecl& k : c1403::settingsDecl().keys)
        if (k.section == "folders") folders.insert(k.key);
    CHECK((folders == std::set<std::string>{"presets", "host-drive", "programs"}));
}

TEST(app1403_chrome) {
    const shell::Chrome& c = c1403::chrome1403();
    const auto problems = shell::checkChrome(c, c1403::chrome1403Names());
    for (const auto& p : problems) std::fprintf(stderr, "  %s\n", p.c_str());
    CHECK(problems.empty());
    CHECK(c.dark.has_value());
    // Each glass's LCD colours are the generator's palette of it; the glass is clear.
    const auto of = [](c1403::faceplate::Rgba a) { return shell::Colour{a.r, a.g, a.b, a.a}; };
    for (const auto& [names, lcd] : {std::pair{c1403::lcd::kPc1403Colours, &c1403::faceplate::pc1403Lcd()},
                                     std::pair{c1403::lcd::kPc1401Colours, &c1403::faceplate::pc1401Lcd()},
                                     std::pair{c1403::lcd::kPc1360Colours, &c1403::faceplate::pc1360Lcd()}}) {
        CHECK(c.light.named(names.ink) == of(lcd->palette.dotOn));
        CHECK_EQ(c.light.named(names.glass).a, 0);
    }
    // The usable width: the letter-key pitch of Calc-U-1600's limit (37.05)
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
    const shell::HitMap m = c1403::faceplateHitMap(calcu::machine::ModelId{"PC-1403H"});
    CHECK(m.display.has_value());
    CHECK(m.distance == c1403::kFaceplateHitDistance);
    // The PC-1403 shares the PC-1403H's table, the PC-1402 the PC-1401's,
    // each with its own art; another product's model has none.
    CHECK(c1403::faceplateLayout(calcu::machine::ModelId{"PC-1403"}) == &c1403::faceplate::pc1403Layout());
    CHECK(c1403::faceplateLayout(calcu::machine::ModelId{"PC-1401"}) == &c1403::faceplate::pc1401Layout());
    CHECK(c1403::faceplateLayout(calcu::machine::ModelId{"PC-1402"}) == &c1403::faceplate::pc1401Layout());
    CHECK_EQ(std::string(c1403::faceplateArt(calcu::machine::ModelId{"PC-1402"})), std::string("pc1402.png"));
    CHECK_EQ(std::string(c1403::faceplateArt(calcu::machine::ModelId{"PC-1403H"})), std::string("pc1403h.png"));
    CHECK(c1403::faceplateArt(calcu::machine::ModelId{"PC-1500"}) == nullptr);
    CHECK(c1403::faceplateLayout(calcu::machine::ModelId{"PC-1500"}) == nullptr);
    CHECK(c1403::faceplateHitMap(calcu::machine::ModelId{"PC-1500"}).keys.empty());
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
    for (const Group& g : {Group{c1403::lcd::pc1403LcdLayout(), c1403::faceplate::pc1403Layout(),
                               c1403::faceplate::pc1403Lcd(), c1403::Sc61860Lcd::pc1403(), "PC-1403"},
                         Group{c1403::lcd::pc1401LcdLayout(), c1403::faceplate::pc1401Layout(),
                               c1403::faceplate::pc1401Lcd(), c1403::Sc61860Lcd::pc1401(), "PC-1402"}}) {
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
                           Model{"PC-1360", c1403::Sc61860Keyboard::pc1360(), c1403::modelOf(c1403::kPc1360)->cyclesPerSecond}}) {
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
}

TEST(app1403_web_part_requests) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r;
    const sessions::ReplyMessage p = r.ask("c1403.shell-product");
    CHECK(p.done && p.result);
    if (p.done && p.result) {
        const Value v = p.result->toValue();
        CHECK_EQ(text(v.find("product") ? v.find("product")->find("name") : nullptr), std::string("Calc-U-1403"));
        CHECK(v.find("chrome") != nullptr);
    }
    const sessions::ReplyMessage f = r.ask("c1403.faceplate-map", Value::object({{"model", "PC-1403H"}}));
    CHECK(f.done && f.result);
    if (f.done && f.result) {
        const Value v = f.result->toValue();
        CHECK_EQ(text(v.find("model")), std::string("PC-1403H"));
        CHECK(v.find("lcd") != nullptr && v.find("keys") != nullptr);
    }
    const sessions::ReplyMessage small = r.ask("c1403.faceplate-map", Value::object({{"model", "PC-1403"}}));
    CHECK(small.done && small.result && text(small.result->toValue().find("model")) == "PC-1403");
    CHECK(!r.ask("c1403.faceplate-map", Value::object({{"model", "PC-1500"}})).done);
}

// The CE-140F and the host drive together: the CE-140F's Y: takes no disk
// while the folder is Y:, the reason in the control state, and its lamp
// lights for the folder; Unmount frees it.
TEST(app1403_y_is_the_host_drive) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    calcu::testing::TempFolder folder("c1403-app-y-host");
    Rig r("", true);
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

#ifdef CALCU_WEB_TEST_AIDS
// The Web tests' `c1403.display-text`: the display read with the ROM
// set's font, the indicators on.
TEST(app1403_web_part_display_text) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r;
    std::string rows;
    const bool asked = r.until([&] {
        const sessions::ReplyMessage d = r.ask("c1403.display-text");
        if (!d.done || !d.result) return false;
        const Value v = d.result->toValue();
        const Value* list = v.find("rows");
        rows.clear();
        if (list && list->elements())
            for (const Value& row : *list->elements()) rows += text(&row);
        return rows.find("MEMORY ALL CLEAR O.K.?") != std::string::npos;
    });
    CHECK(asked);
}
#endif

// examples/bundle.yaml reads: the startup presets, which a fresh install sets
// for their models (none for the PC-1401 and PC-1402), and the examples in its order,
// each with the files it needs.
TEST(app1403_bundle_file_reads) {
    const calcu::presets::DirectoryPresetBundle bundle("examples");
    const auto read = calcu::presets::readBundleFile(bundle);
    const auto* entries = std::get_if<std::vector<calcu::presets::BundleEntry>>(&read);
    CHECK(entries != nullptr);
    if (!entries) return;
    std::vector<std::string> got;
    for (const auto& e : *entries) got.push_back((e.startup ? "startup " : e.group + " ") + e.preset);
    const std::vector<std::string> want = {"startup startup/default-pc1403h.pc1403h", "startup startup/default-pc1403.pc1403",
                                           "startup startup/default-pc1360.pc1360",
                                           "Printer printer/calendar.pc1403h", "Printer printer/ce126p-charset.pc1403h",
                                           "Printer printer/calendar.pc1401", "Printer printer/ce126p-charset.pc1401"};
    CHECK(got == want);
    for (const std::string& m : c1403::settingsDecl().models) {
        const calcu::settings::KeyDecl* k = c1403::settingsDecl().find("preset", m);
        CHECK(k != nullptr);
        if (k) CHECK_EQ(k->firstValue, std::string(m == "PC-1403H"  ? "examples:startup/default-pc1403h.pc1403h"
                                                   : m == "PC-1403" ? "examples:startup/default-pc1403.pc1403"
                                                   : m == "PC-1360" ? "examples:startup/default-pc1360.pc1360"
                                                                    : ""));
    }
    for (const auto& e : *entries) {
        if (e.preset == "printer/calendar.pc1403h") CHECK(e.files == std::vector<std::string>{"printer/calendar.bas"});
        if (e.preset == "printer/calendar.pc1401") CHECK(e.files == std::vector<std::string>{"printer/calendar-1401.bas"});
    }
}

// BEEP through the audio sink at regular speed, at 48 000 samples per
// second; at full speed nothing is heard.
TEST(app1403_buzzer_heard_at_regular_speed_only) {
    SKIP_UNLESS(romsPresent(), kNoRoms);
    Rig r("", false, true);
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
