// `expect` and `wait` on the PC-1403H through the harness, with its real
// ROMs: the cold boot's MEMORY ALL CLEAR O.K.?, ENTER, the prompt's 0.; a
// text the display does not show is refused. Skipped without roms/.

#include <memory>
#include <string>

#include "HarnessProduct.hpp"
#include "Product1403.hpp"
#include "TestHarness.hpp"
#include "harness/Run.hpp"

namespace {

struct Run {
    std::unique_ptr<calcu::harness::HarnessProduct> product = c1403::makeHarnessProduct();
    std::unique_ptr<calcu::harness::Server> server;
    std::string error;
    Run() { server = calcu::harness::Server::start(*product, {}, &error); }
    ~Run() {
        if (server) server->finish();
    }
    std::string line(const std::string& l) { return server->line(l).text; }
};

bool starts(const std::string& s, const std::string& part) { return s.rfind(part, 0) == 0; }

} // namespace

TEST(harness_expect_after_cold_boot_and_enter) {
    SKIP_UNLESS(c1403::lookUpRoms("roms").ok(), "the PC-1403H ROMs are not in roms/ (roms/fetch_roms.sh)");
    Run r;
    CHECK(r.server != nullptr);
    if (!r.server) return;
    CHECK_EQ(r.line("model PC-1403H"), std::string("done\n"));
    CHECK_EQ(r.line("cold-boot"), std::string("done\n"));
    CHECK(starts(r.line("wait"), "done"));
    CHECK(r.line("wait").find("hour reached: no") != std::string::npos);
    CHECK_EQ(r.line("expect MEMORY ALL CLEAR O.K.?"), std::string("done\n"));
    CHECK_EQ(r.line("key enter"), std::string("done\n"));
    CHECK(starts(r.line("wait"), "done"));
    CHECK_EQ(r.line("expect 0."), std::string("done\n"));
    CHECK_EQ(r.line("not-expect MEMORY"), std::string("done\n"));
    const std::string wrong = r.line("expect MEMORY ALL CLEAR O.K.?");
    CHECK(starts(wrong, "refused: Expected MEMORY ALL CLEAR O.K.?; the display shows "));
    CHECK(wrong.find("0.") != std::string::npos);
    CHECK_EQ(r.line("expect /^ *0\\.$/"), std::string("done\n"));
}
