// The ROM sources of Calc-U-SDK (machines/*/disasm/, of every model of the
// product and the PC-1360 and the PC-1350 with both their ROM versions) read from their
// .dbg.json and from their comments agree on every code line
// (debugger/tests/RomSourceAgreement.hpp); skipped without the SDK
// checkout (CALCU_SDK_DIR) beside this one.

#include <cstdio>
#include <filesystem>
#include <set>
#include <string>

#include "TestHarness.hpp"
#include "debugger/tests/RomSourceAgreement.hpp"

TEST(rom_source_debug_info_agrees_with_comments) {
    const std::string sdk = CALCU_SDK_DIR;
    SKIP_UNLESS(std::filesystem::is_directory(sdk + "/machines"), "Calc-U-SDK is not at hand");
    std::set<std::string> machines;
    for (const auto& e : std::filesystem::directory_iterator(sdk + "/machines"))
        if (std::filesystem::is_directory(e.path() / "disasm")) machines.insert(e.path().filename().generic_string());
    CHECK(machines.count("pc1500") && machines.count("pc1600") && machines.count("pc1403"));
    for (const std::string& machine : machines) {
        std::printf("── %s\n", machine.c_str());
        const calcu::debugger::test::RomSourceAgreement r =
            calcu::debugger::test::compareRomSources(sdk + "/machines/" + machine + "/disasm", "roms");
        CHECK(r.sources > 0);
        CHECK_EQ(r.noImage, 0);
        CHECK_EQ(r.unusable, 0);
        CHECK(r.codeLines > 0);
        CHECK_EQ(r.differences, 0);
    }
}
