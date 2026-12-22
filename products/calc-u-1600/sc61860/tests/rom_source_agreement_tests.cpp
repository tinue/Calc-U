// The ROM sources of Calc-U-SDK (machines/*/disasm/, those of the PC-1403,
// PC-1401, PC-1421 and PC-1360 with both its ROM versions) read from their
// .dbg.json and from their comments agree on every code line
// (debugger/tests/RomSourceAgreement.hpp); skipped without the SDK
// checkout (CALCU_SDK_DIR) beside this one.

#include <cstdio>
#include <filesystem>
#include <string>

#include "TestHarness.hpp"
#include "debugger/tests/RomSourceAgreement.hpp"

TEST(rom_source_debug_info_agrees_with_comments) {
    const std::string sdk = CALCU_SDK_DIR;
    SKIP_UNLESS(std::filesystem::is_directory(sdk + "/machines"), "Calc-U-SDK is not at hand");
    for (const char* machine : {"pc1403", "pc1401", "pc1421", "pc1360"}) {
        std::printf("── %s\n", machine);
        const calcu::debugger::test::RomSourceAgreement r =
            calcu::debugger::test::compareRomSources(sdk + "/machines/" + machine + "/disasm", "roms");
        CHECK(r.sources > 0);
        CHECK_EQ(r.noImage, 0);
        CHECK_EQ(r.unusable, 0);
        CHECK(r.codeLines > 0);
        CHECK_EQ(r.differences, 0);
    }
}
