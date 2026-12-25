// The ROM sources of Calc-U-SDK (machines/*/disasm/, of every model of the
// product and the PC-1360 and the PC-1350 with both their ROM versions) read from their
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
    for (const char* machine : {"pc1500", "pc1600", "pc1403", "pc1401", "pc1421", "pc1261", "pc1460", "pc1360", "pc1475", "pc1350"}) {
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
