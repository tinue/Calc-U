// What Calc-U-1600 gives the shell, checked against each model's control
// state, and the help address and the About texts.
#include "SessionFixture.hpp"
#include "TestHarness.hpp"
#include "app/SharpChrome.hpp"
#include "app/SharpShellProduct.hpp"
#include "control/ControlState.hpp"
#include "shell/ValueForms.hpp"

#include <cstdio>
#include <string>
#include <vector>

using sessionfixture::SessionFixture;
using sessionfixture::romsPresent;

TEST(shell_product_complete) {
    SKIP_UNLESS(romsPresent(), "no ROMs in roms/");
    const calcu::shell::ShellProduct p = cu1600::shellProduct("1.0", "test", true);
    SessionFixture f;
    std::vector<calcu::sessions::Value> states;
    for (const char* model : {"PC-1500", "PC-1500A", "PC-1600", "PC-1403H", "PC-1403", 
                              "PC-1401", "PC-1402", "PC-1421", "PC-1360", "PC-1261", "PC-1460", "PC-1350", "PC-1350J"}) {
        CHECK(model == std::string("PC-1500") ? f.start(model) : f.model(model));
        if (std::string(model) == "PC-1600") CHECK(f.attach("CE-1600P"));
        if (std::string(model) == "PC-1403H")   // its two drives
            CHECK(f.ok(calcu::startup::kAttachCommand,
                       calcu::sessions::Value::object({{"place", "disk-drive"}, {"peripheral", "CE-140F"}})));
        const auto* cs = f.state<calcu::control::ControlState>(calcu::control::kControlStateTopic);
        CHECK(cs != nullptr);
        if (!cs) continue;
        const std::vector<std::string> problems = calcu::shell::checkShellProduct(p, cs->toValue());
        for (const auto& s : problems) std::fprintf(stderr, "  %s: %s\n", model, s.c_str());
        CHECK(problems.empty());
        states.push_back(cs->toValue());
    }
    // Across the models: every media place an item names is listed.
    const std::vector<std::string> across = calcu::shell::checkShellProduct(p, states);
    for (const auto& s : across) std::fprintf(stderr, "  %s\n", s.c_str());
    CHECK(across.empty());
    CHECK(p.nameAndSave.slotButtons);
    CHECK_EQ(calcu::shell::nameAndSavePrompt(p, "slot-1"), std::string("Instance name:"));
    CHECK_EQ(calcu::shell::nameAndSavePrompt(p, "floppy"), std::string("Disk name:"));
    CHECK_EQ(calcu::shell::nameAndSavePrompt(p, "floppy-y"), std::string("Disk name:"));
    CHECK_EQ(calcu::shell::nameAndSavePrompt(p, "cassette"), std::string("Cassette name:"));
    std::vector<std::string> items;
    for (const auto& i : p.items) items.push_back(i.label);
    CHECK(items == (std::vector<std::string>{"Host Drive…", "Unmount", "Trace", "Run Log"}));
    std::vector<std::string> web;   // no trace on the Web; the host drive's items follow the session
    for (const auto& i : cu1600::shellProduct("1.0", "", false).items) web.push_back(i.label);
    CHECK(web == (std::vector<std::string>{"Host Drive…", "Unmount"}));
    // The program loader's files: the library's Load Program… and its filter.
    CHECK(p.programSuffixes.has_value());
    CHECK_EQ(calcu::shell::programFileFilter(p), std::string("Programs (*.bas *.bbin *.tap *.img *.wav *.bin *.asm);;All Files (*)"));
}

TEST(help_address_and_about_texts) {
    const calcu::shell::ShellProduct p = cu1600::shellProduct("0.9.0", "abc123", true);
    CHECK_EQ(p.helpUrl, std::string("https://calc-u.org/1600/"));
    const calcu::shell::AboutModel a = calcu::shell::about(p);
    CHECK_EQ(a.name, std::string("Calc-U-1600"));
    CHECK_EQ(a.version, std::string("Version 0.9.0 (abc123)"));
    CHECK(a.lines.size() == 2 && a.lines[0] == "An emulator of the Sharp PC-1500/1500A/1600, PC-1403H/1403, PC-1401/1402, PC-1421, PC-1460, PC-1360, PC-1350 and PC-1261 pocket computers.");
    CHECK(p.aboutLabel == "About Calc-U-1600…");
    CHECK_EQ(a.links.size(), std::size_t{2});
    CHECK(a.links.size() == 2 && a.links[0].first == "GitHub" && a.links[0].second == "https://github.com/tinue/Calc-U");
    CHECK(a.links.size() == 2 && a.links[1].first == "Support" &&
          a.links[1].second == "https://github.com/tinue/Calc-U/issues");
}

// The chrome: every colour the GUIs name is in both sets.
TEST(sharp_chrome_complete) {
    const calcu::shell::Chrome& c = cu1600::sharpChrome();
    const auto problems = calcu::shell::checkChrome(c, cu1600::sharpChromeNames());
    for (const auto& p : problems) std::printf("  %s\n", p.c_str());
    CHECK(problems.empty());
    CHECK(c.dark.has_value());
    CHECK(calcu::shell::toValue(c).find("dark") != nullptr);
}
