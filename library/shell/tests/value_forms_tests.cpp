// The shell's data in the Value forms the Web page reads (shell/ValueForms).
#include "TestHarness.hpp"
#include "sessions/Value.hpp"
#include "shell/ValueForms.hpp"

using namespace calcu;
using sessions::Value;

// What the page needs of the product: its name and help address, the
// uploads' accept list, Name & Save, the items by id.
TEST(shell_product_value_form) {
    shell::ShellProduct p;
    p.name = "Test-Product";
    p.version = "1.0";   // not in the form: the page has its own
    p.helpUrl = "https://example.org/";
    p.presetUploads = ".tp,.yaml";
    p.items.push_back(shell::ProductItem{shell::MenuGroup::FileMedia, "mount", "Mount…", "t.mount", {}});
    const Value want = Value::object({{"name", "Test-Product"},
                                      {"helpUrl", "https://example.org/"},
                                      {"presetUploads", ".tp,.yaml"},
                                      {"programSuffixes", Value()},
                                      {"nameAndSave", Value::object({{"slotButtons", false}})},
                                      {"items", Value(Value::Array{Value::object({{"id", "mount"}, {"label", "Mount…"}})})}});
    CHECK_EQ(sessions::toText(shell::toValue(p)), sessions::toText(want));
    // A program loader's suffixes per kind, for the page's accept lists.
    p.programSuffixes = std::vector<std::string>{".tb", ".wav", ".tc"};
    CHECK_EQ(sessions::toText(*shell::toValue(p).find("programSuffixes")),
             sessions::toText(Value(Value::Array{".tb", ".wav", ".tc"})));
    p.nameAndSave.slotButtons = true;
    CHECK_EQ(sessions::toText(*shell::toValue(p).find("nameAndSave")),
             sessions::toText(Value::object({{"slotButtons", true}})));
}

// About as the page draws it, with the text Copy puts on the clipboard.
TEST(about_value_form) {
    shell::ShellProduct p;
    p.name = "Test-Product";
    p.version = "1.0";
    p.aboutLines = {"one"};
    p.aboutLinks = {{"Source", "https://example.org/src"}};
    const shell::AboutModel a = shell::about(p, {{"OS", "macOS"}});
    const Value want = Value::object({{"title", "About Test-Product"},
                                      {"name", "Test-Product"},
                                      {"version", "Version 1.0"},
                                      {"lines", Value(Value::Array{"one"})},
                                      {"links", Value(Value::Array{Value(Value::Array{"Source", "https://example.org/src"})})},
                                      {"sections", Value(Value::Array{Value::object(
                                                       {{"heading", "Support Information"},
                                                        {"rows", Value(Value::Array{Value(Value::Array{"OS", "macOS"})})}})})},
                                      {"text", shell::aboutText(a)}});
    CHECK_EQ(sessions::toText(shell::toValue(a)), sessions::toText(want));
}

// A menu item with every member, its kind, role and shortcut by name.
TEST(menu_item_value_form) {
    shell::MenuItem i;
    i.kind = shell::MenuItem::Kind::Submenu;
    i.id = "x";
    i.role = shell::MenuItem::Role::Preferences;
    i.shortcut = shell::MenuItem::Shortcut::ColdBoot;
    i.children.push_back(shell::MenuItem{});
    const Value v = shell::toValue(i);
    std::vector<std::string> keys;
    for (const auto& m : *v.members()) keys.push_back(m.key);
    CHECK(keys == (std::vector<std::string>{"kind", "id", "label", "checkable", "checked", "enabled", "reason", "role",
                                            "shortcut", "command", "args", "children", "confirm", "destructive"}));
    CHECK_EQ(*v.find("kind")->string(), std::string("submenu"));
    CHECK_EQ(*v.find("role")->string(), std::string("preferences"));
    CHECK_EQ(*v.find("shortcut")->string(), std::string("cold-boot"));
    CHECK_EQ(*(*v.find("children")->elements())[0].find("kind")->string(), std::string("action"));
}

// The bar's groups and controls by name.
TEST(bar_value_form) {
    shell::BarGroupModel g{shell::BarGroup::Media, {}, true};
    shell::BarControl c;
    c.kind = shell::BarControl::Kind::PlacePicker;
    c.id = "printer";
    g.controls.push_back(c);
    const Value v = shell::toValue(std::vector<shell::BarGroupModel>{g});
    const Value& group = (*v.elements())[0];
    CHECK_EQ(*group.find("group")->string(), std::string("Media"));
    CHECK(*group.find("pushed")->boolean());
    const Value& control = (*group.find("controls")->elements())[0];
    CHECK_EQ(*control.find("kind")->string(), std::string("picker"));
    CHECK_EQ(*control.find("id")->string(), std::string("printer"));
}

// A shown dialog row: its row, value, choices as pairs, min and max null when unset.
TEST(dialog_value_form) {
    shell::ShownRow r;
    r.row = {shell::DialogRow::Widget::Integer, "trace", "max", "Max"};
    r.value = "5";
    r.choices = {{"a", "A"}};
    r.min = 1;
    const Value v = shell::toValue(std::vector<shell::ShownSection>{{"Tracing", {r}}});
    const Value& row = (*(*v.elements())[0].find("rows")->elements())[0];
    CHECK_EQ(*row.find("row")->find("widget")->string(), std::string("integer"));
    CHECK_EQ(sessions::toText(*row.find("choices")), sessions::toText(Value(Value::Array{Value(Value::Array{"a", "A"})})));
    CHECK(*row.find("min")->integer() == 1);
    CHECK(row.find("max")->isNull());
}

// The Settings window: null for a product without pages.
TEST(settings_window_value_form) {
    CHECK(shell::toValue(shell::ShownSettings{}).isNull());
    shell::ShownRow r;
    r.row = {shell::DialogRow::Widget::Checkbox, "test", "flag", "Flag"};
    r.name = "Flag, Values";
    r.resetTip = "Reset to off";
    shell::ShownSettings w;
    w.pages = {{"general", "General", "Start", "How it starts", {{"Values", {r}, "values"}}}};
    shell::ShownRow rom;
    rom.row = {shell::DialogRow::Widget::Choice, "rom", "B", "ROM"};
    rom.state = {.enabled = false, .reason = "One ROM"};
    w.pages.push_back({"models", "Models", "", "", {}, "Intro.", "Short.", {{"A", "A / B", {{"B", {}}, {"", rom}}}}});
    w.page = "general";
    w.message = "Fine.";
    const Value v = shell::toValue(w);
    const Value& box = (*(*v.find("pages")->elements())[0].find("sections")->elements())[0];
    const Value& row = (*box.find("rows")->elements())[0];
    CHECK_EQ(*box.find("id")->string(), std::string("values"));
    CHECK_EQ(*row.find("row")->find("widget")->string(), std::string("checkbox"));
    CHECK_EQ(*row.find("name")->string(), std::string("Flag, Values"));
    CHECK_EQ(*row.find("resetTip")->string(), std::string("Reset to off"));
    CHECK_EQ(*v.find("page")->string(), std::string("general"));
    CHECK_EQ(v.find("columns")->elements()->size(), std::size_t{4});
    const Value& group = (*(*v.find("pages")->elements())[1].find("groups")->elements())[0];
    CHECK_EQ(*group.find("label")->string(), std::string("A / B"));
    const Value::Array& cells = *group.find("cells")->elements();
    CHECK(*cells[0].find("text")->string() == "B" && cells[0].find("row")->isNull());
    CHECK(!*cells[1].find("row")->find("enabled")->boolean() && *cells[1].find("row")->find("reason")->string() == "One ROM");
    CHECK_EQ(*v.find("message")->string(), std::string("Fine."));
}

TEST(hit_map_value_form) {
    shell::HitMap m;
    m.keys.push_back({machine::KeyId{"a"}, shell::Rect{1, 2, 3, 4}});
    m.keys.push_back({machine::KeyId{"b"}, shell::Rect{5, 6, 7, 8}});
    m.display = shell::Rect{10, 20, 30, 40};
    m.distance = 24;
    const Value want = Value::object(
        {{"distance", 24.0},
         {"display", Value::object({{"x", 10.0}, {"y", 20.0}, {"w", 30.0}, {"h", 40.0}})},
         {"keys", Value(Value::Array{Value::object({{"name", "a"}, {"x", 1.0}, {"y", 2.0}, {"w", 3.0}, {"h", 4.0}}),
                                     Value::object({{"name", "b"}, {"x", 5.0}, {"y", 6.0}, {"w", 7.0}, {"h", 8.0}})})}});
    CHECK_EQ(sessions::toText(shell::toValue(m)), sessions::toText(want));
    // No display area: no member `display`.
    m.display.reset();
    CHECK(shell::toValue(m).find("display") == nullptr);
}
