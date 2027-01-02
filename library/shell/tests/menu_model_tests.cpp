// The menu model.
#include "TestHarness.hpp"
#include "TestShellPart.hpp"
#include "shell/BarModel.hpp"
#include "shell/MenuModel.hpp"
#include <string>
#include <vector>

using namespace calcu;
using namespace calcu::shell;
namespace st = calcu::shell::test;
using sessions::Value;

namespace {

const Traits kQt{true, true, false};
const Traits kWeb{false, false, true};

std::vector<std::string> ids(const std::vector<MenuItem>& items) {
    std::vector<std::string> out;
    for (const auto& i : items) out.push_back(i.kind == MenuItem::Kind::Separator ? "-" : i.id);
    return out;
}
std::vector<std::string> menuIds(const std::vector<Menu>& ms) {
    std::vector<std::string> out;
    for (const auto& m : ms) out.push_back(m.id);
    return out;
}
std::string join(const std::vector<std::string>& xs) {
    std::string s;
    for (const auto& x : xs) s += (s.empty() ? "" : " ") + x;
    return s;
}

} // namespace

// Copy Screen is disabled with its reason on a model the product names.
TEST(copy_screen_by_model) {
    auto p = st::product();
    p.copyScreen = true;
    const auto in = st::inputs();
    const std::string running = read::text(in.controlState, "model");
    p.noCopyScreen = {{"Another", "Not here."}};
    CHECK(findItem(menus(in, p, kQt), "copy-screen")->enabled);
    p.noCopyScreen[running] = "Its size is not known.";
    const auto ms = menus(in, p, kQt);
    CHECK(!findItem(ms, "copy-screen")->enabled);
    CHECK_EQ(findItem(ms, "copy-screen")->reason, std::string("Its size is not known."));
}

TEST(menus_and_items_in_order) {
    auto p = st::product();
    p.copyScreen = true;
    p.pasteText = true;
    const auto ms = menus(st::inputs(), p, kQt);
    CHECK_EQ(join(menuIds(ms)), std::string("file edit machine help"));
    CHECK_EQ(join(ids(findMenu(ms, "file")->items)),
             std::string("load-preset examples - load-overlay - mount-drive - settings quit"));
    CHECK_EQ(join(ids(findMenu(ms, "edit")->items)), std::string("copy-screen paste-text"));
    CHECK_EQ(join(ids(findMenu(ms, "machine")->items)),
             std::string("model variants-model peripherals - reset cold-boot resume disk-thing"));
    CHECK_EQ(join(ids(findMenu(ms, "help")->items)), std::string("help show-app-log about"));
    CHECK_EQ(findItem(ms, "load-preset")->label, std::string("Load Preset…"));
    CHECK_EQ(findItem(ms, "settings")->label, std::string("Settings…"));
    CHECK_EQ(findItem(ms, "cold-boot")->label, std::string("Cold boot"));
    CHECK_EQ(findItem(ms, "help")->label, std::string("Test-Product Help"));
    CHECK_EQ(findItem(ms, "about")->label, std::string("About Test-Product"));
    // Examples ▸: one submenu per group of the preset list, in order.
    const MenuItem* ex = findItem(ms, "examples");
    CHECK_EQ(join(ids(ex->children)), std::string("examples-Games examples-Math"));
    const MenuItem* one = findItem(ms, "example-examples:games/one.test");
    CHECK(one != nullptr);
    CHECK_EQ(one->command.value, std::string("load-preset"));
    CHECK(one->args == Value::object({{"ref", "examples:games/one.test"}}));
}

// Only the examples of the running model's family; without any the item stays,
// disabled. A group for every model is always there.
TEST(examples_of_the_running_models_family) {
    const auto list = [](std::vector<calcu::machine::ModelId> games, std::vector<calcu::machine::ModelId> math) {
        calcu::presets::PresetListReply r;
        using K = calcu::presets::PresetListEntry::Kind;
        r.entries.push_back({"examples:one.test", {}, "One", "", K::Example, "Games", {}, std::move(games)});
        r.entries.push_back({"examples:sum.test", {}, "Sum", "", K::Example, "Math", {}, std::move(math)});
        return r.toValue();
    };
    using calcu::machine::ModelId;
    auto in = st::inputs();   // the Model-A runs
    const auto examples = [&] {
        const auto ms = menus(in, st::product(), kQt);
        const MenuItem* ex = findItem(ms, "examples");
        return ex ? *ex : MenuItem{};
    };
    in.presetList = list({ModelId{"Model-A"}, ModelId{"Model-C"}}, {ModelId{"Model-B"}});
    CHECK_EQ(join(ids(examples().children)), std::string("examples-Games"));
    in.presetList = list({ModelId{"Model-B"}}, {});
    CHECK_EQ(join(ids(examples().children)), std::string("examples-Math"));
    CHECK(examples().enabled);
    in.presetList = list({ModelId{"Model-B"}}, {ModelId{"Model-B"}});
    CHECK(examples().kind == MenuItem::Kind::Submenu && examples().children.empty() && !examples().enabled);
    CHECK_EQ(examples().reason, std::string("There are no examples for the Model-A."));
}

TEST(item_without_function_and_empty_menu_left_out) {
    auto in = st::inputs();
    in.presetList = Value();   // no examples: no Examples ▸
    auto cs = st::controlState();
    cs.actions.erase(cs.actions.begin() + 1);   // no Cold boot action: no item
    in.controlState = cs.toValue();
    auto p = st::product();
    p.items.clear();
    const auto ms = menus(in, p, kQt);
    CHECK_EQ(join(menuIds(ms)), std::string("file machine help"));   // no Edit: neither Copy Screen nor Paste Text
    CHECK(findItem(ms, "examples") == nullptr);
    CHECK(findItem(ms, "cold-boot") == nullptr);
    CHECK(findItem(ms, "reset") != nullptr);
    CHECK_EQ(join(ids(findMenu(ms, "file")->items)), std::string("load-preset - settings quit"));
    // A product without a help address: the Help item disabled, with its reason; About stays.
    p.helpUrl.clear();
    const auto noHelp = menus(in, p, kQt);
    CHECK_EQ(join(ids(findMenu(noHelp, "help")->items)), std::string("help show-app-log about"));
    const MenuItem* help = findItem(noHelp, actions::kHelp);
    CHECK(help != nullptr && !help->enabled && help->reason == kNoHelpYet);
}

TEST(model_menu_marks_running_and_sends_model) {
    const auto ms = menus(st::inputs(), st::product(), kQt);
    const MenuItem* model = findItem(ms, "model");
    CHECK_EQ(join(ids(model->children)), std::string("model-Model-A model-Model-B"));
    const MenuItem* a = findItem(ms, "model-Model-A");
    const MenuItem* b = findItem(ms, "model-Model-B");
    CHECK(a->checkable && a->checked);
    CHECK(a->command.value.empty());   // the running one sends nothing
    CHECK(!b->checked);
    CHECK_EQ(b->command.value, std::string("model"));
    CHECK(b->args == Value::object({{"name", "Model-B"}}));
}

TEST(variant_submenus_for_model_and_peripheral) {
    auto cs = st::controlState();
    st::plug(cs, "aux", "test-plotter");
    const auto ms = menus(st::inputs(cs.toValue()), st::product(), kQt);
    const MenuItem* vm = findItem(ms, "variants-model");
    CHECK_EQ(vm->label, std::string("Revision"));   // the product's label
    CHECK_EQ(join(ids(vm->children)), std::string("variant-model-v1 variant-model-v2"));
    CHECK(vm->children[0].checked);
    CHECK_EQ(vm->children[1].command.value, std::string("variant"));
    CHECK(vm->children[1].args == Value::object({{"name", "v2"}}));
    const MenuItem* vp = findItem(ms, "variants-aux-test-plotter");
    CHECK(vp != nullptr);
    CHECK_EQ(vp->label, std::string("Pen"));
    CHECK(vp->children[0].checked);
    CHECK_EQ(vp->children[1].command.value, std::string("attach"));   // the replace by that variant
    CHECK(vp->children[1].args ==
          Value::object({{"place", "aux"}, {"peripheral", "test-plotter"}, {"variant", "pen-2"}}));
    // A peripheral that is not plugged in has no submenu.
    CHECK(findItem(menus(st::inputs(), st::product(), kQt), "variants-aux-test-plotter") == nullptr);
    // A model with one variant or none has none (Model-B).
    CHECK(findItem(menus(st::inputs(st::controlValue("Model-B")), st::product(), kQt), "variants-model") == nullptr);
}

TEST(peripherals_menu_attach_replace_and_detach) {
    auto cs = st::controlState();
    st::plug(cs, "aux", "test-plotter");
    const auto ms = menus(st::inputs(cs.toValue()), st::product(), kQt);
    // Not the module slots (their picker is the media components'), not the host drive.
    CHECK_EQ(join(ids(findItem(ms, "peripherals")->children)),
             std::string("peripheral-printer-test-dotter - peripheral-aux-test-plotter peripheral-aux-test-dotter-2"));
    const MenuItem* td20 = findItem(ms, "peripheral-printer-test-dotter");
    CHECK(!td20->checked);
    CHECK_EQ(td20->command.value, std::string("attach"));
    CHECK(td20->args == Value::object({{"place", "printer"}, {"peripheral", "test-dotter"}}));
    const MenuItem* tp4 = findItem(ms, "peripheral-aux-test-plotter");
    CHECK(tp4->checked);
    CHECK_EQ(tp4->command.value, std::string("detach"));
    CHECK(tp4->args == Value::object({{"place", "aux"}}));
    const MenuItem* td21 = findItem(ms, "peripheral-aux-test-dotter-2");   // the replace: attach, which replaces
    CHECK_EQ(td21->command.value, std::string("attach"));
    CHECK(td21->args == Value::object({{"place", "aux"}, {"peripheral", "test-dotter-2"}}));
}

TEST(menu_shortcuts_qt_and_none_on_web) {
    auto p = st::product();
    p.copyScreen = true;
    p.pasteText = true;
    const auto qt = menus(st::inputs(), p, kQt);
    CHECK(findItem(qt, "load-preset")->shortcut == MenuItem::Shortcut::LoadPreset);
    CHECK(findItem(qt, "reset")->shortcut == MenuItem::Shortcut::Reset);
    CHECK(findItem(qt, "cold-boot")->shortcut == MenuItem::Shortcut::ColdBoot);
    CHECK(findItem(qt, "settings")->shortcut == MenuItem::Shortcut::Preferences);
    CHECK(findItem(qt, "quit")->shortcut == MenuItem::Shortcut::Quit);
    CHECK(findItem(qt, "copy-screen")->shortcut == MenuItem::Shortcut::Copy);
    CHECK(findItem(qt, "paste-text")->shortcut == MenuItem::Shortcut::Paste);
    CHECK(findItem(qt, "resume")->shortcut == MenuItem::Shortcut::None);
    const auto web = menus(st::inputs(), p, kWeb);
    for (const char* id : {"load-preset", "reset", "cold-boot", "settings", "copy-screen", "paste-text"})
        CHECK(findItem(web, id)->shortcut == MenuItem::Shortcut::None);
}

TEST(menu_unavailable_disabled_with_reason) {
    auto cs = st::controlState();
    cs.models[1].available = st::unavailable("Model-B needs a module.");
    cs.actions[0].available = st::unavailable("Reset is not possible now.");
    cs.places[2].fitting[0].available = st::unavailable("TD-20 does not fit now.");
    const auto ms = menus(st::inputs(cs.toValue()), st::product(), kQt);
    const MenuItem* b = findItem(ms, "model-Model-B");
    CHECK(!b->enabled);
    CHECK_EQ(b->reason, std::string("Model-B needs a module."));
    CHECK(!findItem(ms, "reset")->enabled);
    CHECK_EQ(findItem(ms, "reset")->reason, std::string("Reset is not possible now."));
    CHECK(!findItem(ms, "peripheral-printer-test-dotter")->enabled);
    CHECK_EQ(findItem(ms, "peripheral-printer-test-dotter")->reason, std::string("TD-20 does not fit now."));
    CHECK(findItem(ms, "cold-boot")->enabled);
    CHECK(findItem(ms, "cold-boot")->reason.empty());
    // Resume can be used while the machine is paused.
    CHECK(!findItem(ms, "resume")->enabled);
    auto in = st::inputs(cs.toValue());
    in.runState = Value::object({{"paused", true}});
    CHECK(findItem(menus(in, st::product(), kQt), "resume")->enabled);
}

// A model that cannot run is not in the control state's list: the menu and
// the bar's picker leave it out, the other items stay where they are.
TEST(menu_and_bar_leave_out_a_model_the_list_leaves_out) {
    auto cs = st::controlState();
    cs.models.pop_back();   // Model-B cannot run
    const auto in = st::inputs(cs.toValue());
    const auto ms = menus(in, st::product(), kQt);
    CHECK(findItem(ms, "model-Model-A") != nullptr && findItem(ms, "model-Model-A")->checked);
    CHECK(findItem(ms, "model-Model-B") == nullptr);
    CHECK_EQ(join(ids(findItem(ms, "model")->children)), std::string("model-Model-A"));
    auto machineItems = [](const std::vector<Menu>& all) {
        for (const auto& m : all)
            if (m.id == "machine") return join(ids(m.items));
        return std::string();
    };
    CHECK_EQ(machineItems(ms), machineItems(menus(st::inputs(), st::product(), kQt)));   // the Machine menu keeps its items
    const auto b = bar(in, st::product());
    const BarControl* picker = nullptr;
    for (const auto& g : b)
        for (const auto& c : g.controls)
            if (c.id == "model") picker = &c;
    CHECK(picker && picker->choices.size() == 1 && picker->choices[0].label == "Model-A");
}

TEST(menu_roles_and_no_quit_on_web) {
    const auto qt = menus(st::inputs(), st::product(), kQt);
    CHECK(findItem(qt, "settings")->role == MenuItem::Role::Preferences);
    CHECK(findItem(qt, "about")->role == MenuItem::Role::About);
    CHECK(findItem(qt, "quit")->role == MenuItem::Role::Quit);
    int others = 0;   // every other item has no role
    for (const char* id : {"load-preset", "examples", "load-overlay", "model", "reset", "cold-boot", "resume", "help"})
        others += findItem(qt, id)->role == MenuItem::Role::None ? 1 : 0;
    CHECK_EQ(others, 8);
    const auto web = menus(st::inputs(), st::product(), kWeb);
    CHECK(findItem(web, "quit") == nullptr);
    CHECK(findItem(web, "settings") != nullptr);
}

TEST(product_item_in_its_group) {
    auto p = st::product();
    p.items.push_back(ProductItem{MenuGroup::FileOpen, "open-thing", "Open Thing…", "", {}});
    p.items.push_back(ProductItem{MenuGroup::FileEnd, "end-thing", "End Thing", "", {}});
    p.items.push_back(ProductItem{MenuGroup::Edit, "copy-log", "Copy Log", "", {}});
    p.items.push_back(ProductItem{MenuGroup::Help, "tips", "Tips", "", {}});
    const auto ms = menus(st::inputs(), p, kQt);
    CHECK_EQ(join(ids(findMenu(ms, "file")->items)),
             std::string("load-preset examples open-thing - load-overlay - mount-drive - end-thing settings quit"));
    CHECK_EQ(join(ids(findMenu(ms, "edit")->items)), std::string("copy-log"));
    CHECK_EQ(join(ids(findMenu(ms, "help")->items)), std::string("help show-app-log tips about"));
    // Shown and disabled like the shell's own, from its product entry.
    const MenuItem* disk = findItem(ms, "disk-thing");
    CHECK(!disk->enabled);
    CHECK_EQ(disk->reason, std::string("No disk drive."));
    CHECK(disk->command.value.empty());   // the product's act
}

// An item that exists only with its entry: not there while the control
// state leaves the entry out (a host that cannot do it).
TEST(product_item_only_with_its_entry) {
    auto p = st::product();
    p.items.push_back(ProductItem{MenuGroup::MachineEnd, "mount-thing", "Mount Thing…", "tp.mount", {}});
    p.items.back().onlyWithEntry = true;
    CHECK(findItem(menus(st::inputs(), p, kQt), "mount-thing") == nullptr);
    p.items.back().entry = "tp.disk";   // an entry the control state lists
    const MenuItem* listed = findItem(menus(st::inputs(), p, kQt), "mount-thing");
    CHECK(listed && !listed->enabled && listed->reason == "No disk drive.");
}

// A product with a program loader: Load Program… in FileOpen after Load
// Preset… and Examples, in More too; none without a loader, none before
// the start.
TEST(program_items_only_with_a_program_loader) {
    auto p = st::product();
    CHECK(findItem(menus(st::inputs(), p, kQt), actions::kLoadProgram) == nullptr);
    p.programSuffixes = std::vector<std::string>{".tb", ".wav", ".tc"};
    const auto ms = menus(st::inputs(), p, kQt);
    CHECK_EQ(join(ids(findMenu(ms, "file")->items)),
             std::string("load-preset examples load-program - load-overlay - mount-drive - settings quit"));
    const MenuItem* load = findItem(ms, actions::kLoadProgram);
    CHECK(load && load->label == "Load Program…" && load->enabled && load->command.value.empty());
    Traits phone = kWeb;
    phone.mobile = true;
    const auto more = moreItems(menus(st::inputs(), p, phone));
    CHECK_EQ(join(ids(more)).find("heading-file load-preset examples load-program - load-overlay -"), std::size_t{0});
    ShellInputs notStarted;
    notStarted.romsMissing = Value::object({{"text", "ROM files are missing."}});
    CHECK(findItem(menus(notStarted, p, kQt), actions::kLoadProgram) == nullptr);
}

// Load Program…'s one filter of the product's suffixes.
TEST(program_file_filters_from_the_suffixes) {
    auto p = st::product();
    CHECK_EQ(programFileFilter(p), std::string());
    p.programSuffixes = std::vector<std::string>{".tb", ".wav", ".tc"};
    CHECK_EQ(programFileFilter(p), std::string("Programs (*.tb *.wav *.tc);;All Files (*)"));
    // The shell's item id is taken: a product item with it is given twice.
    p.items.push_back(ProductItem{MenuGroup::FileKinds, actions::kLoadProgram, "Mine", "", {}});
    const auto problems = checkShellProduct(p, st::controlValue());
    CHECK_EQ(problems.size(), std::size_t{1});
}

TEST(media_items_where_saved_media_and_kinds) {
    auto in = st::inputs();
    in.media = st::mediaWithKind();
    const auto web = menus(in, st::product(), kWeb);
    CHECK_EQ(join(ids(findMenu(web, "file")->items)),
             std::string("load-preset examples - load-overlay - import-media saved-media mount-drive - settings"));
    CHECK_EQ(findItem(web, "import-media")->label, std::string("Import Media…"));
    CHECK_EQ(findItem(web, "import-media")->command.value, std::string("media.import"));
    CHECK_EQ(findItem(web, "saved-media")->label, std::string("Saved Media…"));
    CHECK(findItem(menus(in, st::product(), kQt), "import-media") == nullptr);   // Qt6: no saved media list
    in.media = Value::object({{"kinds", Value(Value::Array{})}});
    CHECK(findItem(menus(in, st::product(), kWeb), "import-media") == nullptr);   // no kinds of medium
}

TEST(no_machine_menu_without_control_state) {
    ShellInputs in;   // the product could not start
    in.romsMissing = Value::object({{"text", "ROM files are missing."}});
    const auto ms = menus(in, st::product(), kQt);
    CHECK_EQ(join(menuIds(ms)), std::string("file help"));
    CHECK_EQ(join(ids(findMenu(ms, "file")->items)), std::string("settings quit"));
    CHECK_EQ(join(ids(findMenu(ms, "help")->items)), std::string("help show-app-log about"));
}

TEST(model_switch_changes_menu_entries) {
    const auto a = menus(st::inputs(st::controlValue("Model-A")), st::product(), kQt);
    const auto b = menus(st::inputs(st::controlValue("Model-B")), st::product(), kQt);
    CHECK(findItem(a, "model-Model-A")->checked);
    CHECK(findItem(b, "model-Model-B")->checked);
    CHECK(findItem(a, "peripheral-aux-test-plotter") != nullptr);
    CHECK(findItem(b, "peripheral-aux-test-plotter") == nullptr);
    CHECK_EQ(join(ids(findItem(b, "peripherals")->children)), std::string("peripheral-printer-test-dotter"));
}

TEST(check_shell_product_reports_missing_labels) {
    auto p = st::product();
    CHECK(checkShellProduct(p, st::controlValue()).empty());
    p.variantLabels.erase("Model-A");
    p.items.push_back(p.items.front());
    const auto problems = checkShellProduct(p, st::controlValue());
    CHECK_EQ(problems.size(), std::size_t{2});
}

// The shell finds an item by its id through the whole tree, so an id is
// unique among the submenus' items too.
TEST(check_shell_product_refuses_a_duplicate_child_id) {
    auto p = st::product();
    ProductItem sub;
    sub.group = MenuGroup::MachineEnd;
    sub.id = "sub";
    sub.label = "Sub";
    sub.children.push_back(p.items.front());
    p.items.push_back(sub);
    const auto problems = checkShellProduct(p, st::controlValue());
    CHECK_EQ(problems.size(), std::size_t{1});
    CHECK_EQ(problems.front(), "The item id " + p.items.front().id + " is given twice.");
}

// ── The More button ──

namespace {

Traits mobile() {
    Traits t = kWeb;
    t.mobile = true;
    return t;
}

} // namespace

TEST(more_items_are_every_menu_under_its_heading) {
    auto in = st::inputs();
    in.media = st::mediaWithKind();
    auto p = st::product();
    const auto ms = menus(in, p, mobile());
    // The menus are computed without a menu bar too.
    CHECK_EQ(join(menuIds(ms)), std::string("file machine help"));
    // Every item of every menu, each menu after its heading; submenus stay submenus.
    const auto more = moreItems(ms);
    CHECK_EQ(join(ids(more)),
             std::string("heading-file load-preset examples - load-overlay - import-media saved-media mount-drive - settings "
                         "heading-machine model variants-model peripherals - reset cold-boot resume disk-thing "
                         "heading-help help show-app-log about"));
    CHECK(more[0].kind == MenuItem::Kind::Heading);
    CHECK_EQ(more[0].label, std::string("FILE"));
    for (const auto& i : more)
        if (i.id == "model") CHECK(i.kind == MenuItem::Kind::Submenu && !i.children.empty());
    // Quit is in More too where the menus have it.
    bool quit = false;
    for (const auto& i : moreItems(menus(in, p, kQt))) quit = quit || i.id == "quit";
    CHECK(quit);
}

// Mobile: a media place the bar leaves out has a submenu in File: its
// picker's entries to choose, then Name & Save….
TEST(mobile_media_submenu_chooses_and_names_and_saves) {
    auto in = st::inputs();
    in.media = st::mediaWithPlace();
    auto p = st::product();
    auto ms = menus(in, p, mobile());
    const MenuItem* sub = findItem(ms, "media-card");
    CHECK(sub != nullptr);
    CHECK(sub->kind == MenuItem::Kind::Submenu);
    CHECK_EQ(sub->label, std::string("Test card"));
    CHECK_EQ(join(ids(sub->children)), std::string("media-card-0 media-card-1 media-card-2 - media-name-and-save-card"));
    const auto& empty = sub->children[0];
    CHECK_EQ(empty.label, std::string("(empty)"));
    CHECK(empty.checked && empty.command.value.empty());   // chosen: sends nothing
    const auto& blank = sub->children[1];
    CHECK_EQ(blank.label, std::string("Blank"));
    CHECK_EQ(blank.command.value, std::string("media.choose"));
    CHECK(blank.args == Value::object({{"place", "card"}, {"entry", "bundled:Blank.test-card.yaml"}}));
    CHECK(blank.enabled);
    CHECK(!sub->children[2].enabled);   // cannot be chosen now: its hint
    CHECK_EQ(sub->children[2].reason, std::string("In the other reader."));
    const auto& save = sub->children[4];
    CHECK_EQ(save.label, std::string("Name & Save…"));
    CHECK(save.command.value.empty());   // the shell's action
    CHECK(save.args == Value::object({{"place", "card"}}));
    CHECK(!save.enabled);
    CHECK_EQ(save.reason, std::string("Nothing to save."));
    // In More too, in File's media group.
    bool inMore = false;
    for (const auto& i : moreItems(ms)) inMore = inMore || i.id == "media-card";
    CHECK(inMore);
    // The place's `insert` not available: every entry disabled with its reason.
    auto cs = st::controlState();
    cs.mediaPlaces[0].insert = st::unavailable("A card passes.");
    in.controlState = cs.toValue();
    sub = findItem(menus(in, p, mobile()), "media-card");
    CHECK(!sub->children[1].enabled);
    CHECK_EQ(sub->children[1].reason, std::string("A card passes."));
    // A medium the bar keeps, or desktop: no submenu.
    in = st::inputs();
    in.media = st::mediaWithPlace();
    CHECK(findItem(menus(in, p, kWeb), "media-card") == nullptr);
    p.mobileBarMedia = {"test-card"};
    CHECK(findItem(menus(in, p, mobile()), "media-card") == nullptr);
}

TEST(more_cold_boot_asks_first) {
    const auto p = st::product();
    const auto ms = menus(st::inputs(), p, mobile());
    const auto more = moreItems(ms);
    const MenuItem* cold = nullptr;
    for (const auto& i : more)
        if (i.id == "cold-boot") cold = &i;
    CHECK(cold != nullptr);
    CHECK_EQ(cold->confirm, std::string("Cold boot the machine? What it holds in memory is lost."));
    CHECK(cold->destructive);
    CHECK_EQ(cold->command.value, std::string("cold-boot"));
    // In the menus themselves the item asks nothing.
    CHECK(findItem(ms, "cold-boot")->confirm.empty());
    CHECK(!findItem(ms, "cold-boot")->destructive);
    for (const auto& i : more)
        if (i.id != "cold-boot") CHECK(i.confirm.empty());
}

TEST(more_follows_availability) {
    auto cs = st::controlState();
    for (auto& a : cs.actions)
        if (a.command == control::kColdBootAction) a.available = st::unavailable("An operation runs.");
    const auto p = st::product();
    auto more = moreItems(menus(st::inputs(cs.toValue()), p, mobile()));
    auto byId = [&](const char* id) -> const MenuItem* {
        for (const auto& i : more)
            if (i.id == id) return &i;
        return nullptr;
    };
    CHECK(!byId("cold-boot")->enabled);
    CHECK_EQ(byId("cold-boot")->reason, std::string("An operation runs."));
    CHECK(!byId("resume")->enabled);   // not paused
    CHECK(!byId("disk-thing")->enabled);
    CHECK_EQ(byId("disk-thing")->reason, std::string("No disk drive."));
    // Computed again from new inputs: available now, and Resume while paused.
    auto in = st::inputs();
    in.runState = Value::object({{"paused", true}});
    more = moreItems(menus(in, p, mobile()));
    CHECK(byId("cold-boot")->enabled);
    CHECK(byId("resume")->enabled);
}

TEST(media_place_item_only_with_its_media_place) {
    auto p = st::product();
    ProductItem fit{MenuGroup::FileMedia, "arm-card", "Arm Card…", "", {}};
    fit.mediaPlace = "card";
    p.items.push_back(fit);
    // Model-A lists the media place `card`: the item, enabled.
    auto ms = menus(st::inputs(), p, kQt);
    CHECK(findItem(ms, "arm-card") != nullptr);
    CHECK(findItem(ms, "arm-card")->enabled);
    // Its `insert` not available: disabled, with the reason.
    auto cs = st::controlState();
    cs.mediaPlaces[0].insert = st::unavailable("A card passes.");
    ms = menus(st::inputs(cs.toValue()), p, kQt);
    CHECK(!findItem(ms, "arm-card")->enabled);
    CHECK_EQ(findItem(ms, "arm-card")->reason, std::string("A card passes."));
    // Model-B lists none: no item.
    ms = menus(st::inputs(st::controlValue("Model-B")), p, kQt);
    CHECK(findItem(ms, "arm-card") == nullptr);
    // checkShellProduct names a media place that no model lists.
    CHECK(checkShellProduct(p, std::vector<Value>{st::controlValue("Model-A"), st::controlValue("Model-B")}).empty());
    p.items.back().mediaPlace = "cassette";
    const auto problems = checkShellProduct(p, std::vector<Value>{st::controlValue("Model-A"), st::controlValue("Model-B")});
    CHECK_EQ(problems.size(), std::size_t{1});
}

// Name & Save's prompt: the place's own, else the product's.
TEST(name_and_save_prompt_per_place) {
    auto p = st::product();
    CHECK_EQ(nameAndSavePrompt(p, "card"), std::string("Name:"));
    p.nameAndSave.prompt = "Instance name:";
    p.nameAndSave.prompts = {{"card", "Card name:"}, {"slot-2", "Module name:"}};
    CHECK_EQ(nameAndSavePrompt(p, "card"), std::string("Card name:"));
    CHECK_EQ(nameAndSavePrompt(p, "slot-1"), std::string("Instance name:"));
}

TEST(no_settings_item_without_settings) {   // and Traits::about
    Traits t = kWeb;
    t.settings = false;
    auto ms = menus(st::inputs(), st::product(), t);
    CHECK(findItem(ms, "settings") == nullptr);
    CHECK(findItem(ms, "about") != nullptr);
    t.about = false;
    ms = menus(st::inputs(), st::product(), t);
    CHECK(findItem(ms, "about") == nullptr);
    CHECK_EQ(join(ids(findMenu(ms, "help")->items)), std::string("help show-app-log"));
}

// The product's toggles and submenus follow topics of the session and send
// their commands: a toggle sends its checkedArgs while checked, a choice
// nothing while it is the one that runs.
TEST(product_toggle_and_submenu) {
    auto p = st::product();
    ProductItem trace{MenuGroup::MachineEnd, "trace", "Trace", "", {}};
    trace.command = sessions::CommandName{"trace"};
    trace.args = Value::object({{"button", true}});
    trace.checkedBy = ProductItem::Check{sessions::TopicName{"trace"}, "running", Value(true), Value::object({{"off", true}})};
    ProductItem log{MenuGroup::MachineEnd, "log", "Log", "", {}};
    for (const char* id : {"off", "info"}) {
        ProductItem level{MenuGroup::MachineEnd, std::string("log-") + id, id, "", {}};
        level.command = sessions::CommandName{"log-level"};
        level.args = Value::object({{"level", id}});
        level.checkedBy = ProductItem::Check{sessions::TopicName{"log-level"}, "level", Value(id)};
        log.children.push_back(level);
    }
    p.items.push_back(trace);
    p.items.push_back(log);
    CHECK_EQ(productTopics(p).size(), std::size_t{2});
    CHECK(checkShellProduct(p, st::inputs().controlState).empty());
    auto in = st::inputs();
    // No topic yet: nothing checked, each sends its command.
    auto ms = menus(in, p, kQt);
    const MenuItem* t = findItem(ms, "trace");
    CHECK(t && t->checkable && !t->checked && t->command.value == "trace" && read::flag(t->args, "button"));
    in.productTopics["trace"] = Value::object({{"running", true}});
    in.productTopics["log-level"] = Value::object({{"level", "info"}});
    ms = menus(in, p, kQt);
    t = findItem(ms, "trace");
    CHECK(t && t->checked && t->command.value == "trace" && read::flag(t->args, "off"));
    const MenuItem* l = findItem(ms, "log");
    CHECK(l && l->kind == MenuItem::Kind::Submenu);
    CHECK_EQ(join(ids(l->children)), std::string("log-off log-info"));
    const MenuItem* off = findItem(ms, "log-off");
    CHECK(off && !off->checked && off->command.value == "log-level" && read::text(off->args, "level") == "off");
    const MenuItem* info = findItem(ms, "log-info");
    CHECK(info && info->checked && info->command.value.empty());
    // An item that follows a topic and sends nothing is a problem of the data.
    p.items.back().children.front().command = {};
    CHECK(!checkShellProduct(p, st::inputs().controlState).empty());
}

// Module ▸ and the product's submenu from a topic: a section of Machine
// before Reset, one submenu in More; without moduleMenu neither.
TEST(module_section_in_machine_and_in_more) {
    auto p = st::product();
    auto in = st::inputs();
    auto entry = [](const char* group, const char* id, const char* label, bool chosen) {
        return Value::object({{"group", group}, {"id", id}, {"label", label}, {"canChoose", true}, {"chosen", chosen}});
    };
    in.media = Value::object({{"places", Value(Value::Array{Value::object(
        {{"place", "slot-1"}, {"kind", ""},
         {"picker", Value(Value::Array{entry("empty", "", "", false), entry("module", "module:mod-y", "Module Y", true),
                                       entry("module", "module:mod-x", "Module X", false)})}})})}});
    const std::string before = join(ids(findMenu(menus(in, p, kQt), "machine")->items));
    CHECK(findItem(menus(in, p, kQt), "module") == nullptr);

    p.moduleMenu = "Solid State Module";
    ProductItem program{MenuGroup::MachineModule, "program", "Program", "", {}};
    program.childrenFrom = sessions::TopicName{"tp.programs"};
    p.items.push_back(program);
    CHECK_EQ(productTopics(p).size(), std::size_t{1});
    CHECK(checkShellProduct(p, in.controlState).empty());
    auto ms = menus(in, p, kQt);
    const std::string now = join(ids(findMenu(ms, "machine")->items));
    const auto at = before.find("- reset");
    CHECK(at != std::string::npos);
    CHECK_EQ(now, before.substr(0, at) + "- module program " + before.substr(at));
    // The picker's entries in its order.
    const MenuItem* module = findItem(ms, "module");
    CHECK_EQ(module->children.size(), std::size_t{3});
    CHECK_EQ(module->children[0].label, std::string("(empty)"));
    CHECK(module->children[1].checked && module->children[1].command.value.empty());
    CHECK_EQ(module->children[2].command.value, std::string("media.choose"));
    CHECK(module->children[2].args == Value::object({{"place", "slot-1"}, {"entry", "module:mod-x"}}));
    // No topic yet: the submenu is there, disabled.
    CHECK(!findItem(ms, "program")->enabled);
    in.productTopics["tp.programs"] = Value::object(
        {{"available", true},
         {"items", Value(Value::Array{
              Value::object({{"id", "p-1"}, {"label", "01"}, {"command", "key"}, {"args", Value::object({{"n", 1}})}, {"checked", true}}),
              Value::object({{"id", "p-2"}, {"label", "02"}, {"command", "key"}, {"args", Value::object({{"n", 2}})}, {"checked", false}}),
              Value::object({}),
              Value::object({{"id", "p-0"}, {"label", "Out"}, {"command", "key"}, {"available", false}, {"reason", "None."}})})}});
    ms = menus(in, p, kQt);
    const MenuItem* prog = findItem(ms, "program");
    CHECK(prog->enabled);
    CHECK_EQ(join(ids(prog->children)), std::string("p-1 p-2 - p-0"));
    CHECK(prog->children[0].checked && prog->children[0].command.value.empty());
    CHECK(prog->children[1].checkable && prog->children[1].command.value == "key");
    CHECK(prog->children[1].args == Value::object({{"n", 2}}));
    CHECK(!prog->children[3].checkable && !prog->children[3].enabled);
    CHECK_EQ(prog->children[3].reason, std::string("None."));
    // More: one submenu with both, between the same separators.
    const auto groups = bar(in, p, kQt);
    const std::vector<MenuItem>& more = groups.back().controls.front().choices;
    CHECK(join(ids(more)).find("- module-menu - reset") != std::string::npos);
    for (const auto& i : more)
        if (i.id == "module-menu") {
            CHECK_EQ(i.label, std::string("Solid State Module"));
            CHECK_EQ(join(ids(i.children)), std::string("module program"));
        }
}

// Model groups: a group with one model is a plain entry, one with more a
// submenu with its default's name; only the picker's entry starts it.
TEST(model_groups_in_the_menu_and_the_picker) {
    auto cs = st::controlState("Model-B");
    using calcu::machine::ModelGroupId;
    using calcu::machine::ModelId;
    cs.models = {{ModelId{"Model-A"}, {}, ModelGroupId{"Model-A"}, true},
                 {ModelId{"Model-B"}, {}, ModelGroupId{"Model-B"}, false},
                 {ModelId{"Model-C"}, st::unavailable("No ROM."), ModelGroupId{"Model-B"}, true}};
    const auto in = st::inputs(cs.toValue());
    const auto ms = menus(in, st::product(), kQt);
    CHECK_EQ(join(ids(findItem(ms, "model")->children)), std::string("model-Model-A model-group-Model-B"));
    const MenuItem* group = findItem(ms, "model-group-Model-B");
    CHECK(group && group->kind == MenuItem::Kind::Submenu && group->label == "Model-C");
    CHECK(group->command.value.empty() && group->enabled && !group->checkable);
    CHECK_EQ(join(ids(group->children)), std::string("model-Model-B model-Model-C"));
    CHECK(group->children[0].checked && !group->children[1].enabled);
    const auto b = bar(in, st::product());
    const BarControl& picker = b.front().controls.front();
    CHECK(picker.twoLevels && picker.shown == "Model-B");
    CHECK_EQ(picker.choices[0].label, std::string("Model-A"));   // the full name, no bar label
    const MenuItem& entry = picker.choices[1];
    CHECK(entry.kind == MenuItem::Kind::Submenu && entry.command.value == "model" && !entry.checked);
    CHECK(entry.args == Value::object({{"name", "Model-C"}}));
    CHECK(!entry.enabled && entry.reason == "No ROM.");
    // More ▸ Model has the picker's entries; the menu bar's stay submenus.
    const auto& more = b.back().controls.back().choices;
    const auto model = std::find_if(more.begin(), more.end(), [](const MenuItem& i) { return i.id == "model"; });
    CHECK(model != more.end() && model->children == picker.choices);
    // The default runs: its entry has the mark too and sends nothing.
    cs.model = ModelId{"Model-C"};
    cs.models[2].available = {};
    const MenuItem runs = modelItems(cs.toValue(), true)[1];
    CHECK(runs.checked && runs.command.value.empty() && runs.children[1].checked);
    // Without groups: as before.
    CHECK(!bar(st::inputs(), st::product()).front().controls.front().twoLevels);
}
