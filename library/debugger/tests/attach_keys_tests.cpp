// The attach keys' engine (AttachKeys.hpp) and the qualifier it builds
// (Qualifier.hpp), on a table of its own.

#include <string>

#include "TestHarness.hpp"
#include "debugger/AttachKeys.hpp"
#include "debugger/Qualifier.hpp"
#include "machine/DebugTarget.hpp"

namespace {

using namespace calcu::debugger::attach;
using calcu::debugger::Qualifier;

const Table kProgram{{"bin", Kind::Path},
                     {"address", Kind::Number, 0xFFFF},
                     {"bank", Kind::Number, 3, {}, "bank "},
                     {"after", Kind::Choice, 0, {"stopOnEntry", "call", "none"}},
                     {"cleanStart", Kind::Bool}};
const Table kListing{{"path", Kind::Path}, {"bank", Kind::Number, 3, {}, "bank "}};
const Tables kTables{{{"program", Kind::Map}, {"listings", Kind::FileList}, {"symbols", Kind::FileList}},
                     kProgram, kListing, {{"path", Kind::Path}}};

TEST(attach_keys_found_described_and_checked) {
    CHECK(find(kProgram, "address") && !find(kProgram, "Address"));
    CHECK(&itemKeys(kTables, *find(kTables.block, "listings")) == &kTables.listing);
    CHECK(&itemKeys(kTables, *find(kTables.block, "symbols")) == &kTables.symbol);
    CHECK_EQ(describe(*find(kProgram, "bank")), std::string("a number from 0 to 3 (&, 0x or $ for hex)"));
    CHECK_EQ(describe(*find(kProgram, "address")), std::string("a number up to &FFFF (&, 0x or $ for hex)"));
    CHECK_EQ(describe(*find(kProgram, "after")), std::string("one of stopOnEntry, call, none"));
    CHECK_EQ(describe(*find(kProgram, "cleanStart")), std::string("true or false"));
    std::string why;
    CHECK(checkScalar(*find(kProgram, "address"), "&40C5", &why));
    CHECK(checkScalar(*find(kProgram, "address"), "0xFFFF", &why));
    CHECK(!checkScalar(*find(kProgram, "address"), "0x10000", &why) && why.find("&FFFF") != std::string::npos);
    CHECK(!checkScalar(*find(kProgram, "bank"), "4", &why));
    CHECK(checkScalar(*find(kProgram, "after"), "call", &why));
    CHECK(!checkScalar(*find(kProgram, "after"), "Call", &why));
    CHECK(!checkScalar(*find(kProgram, "cleanStart"), "yes", &why));
    CHECK(checkScalar(*find(kProgram, "bin"), "anything", &why));
}

// A bank numbered from its latch value, as its target writes it in hex.
TEST(attach_keys_number_from_a_minimum_in_hex) {
    const Key bank{"bank", Kind::Number, 0x0B, {}, "bank ", 0x08, true};
    CHECK_EQ(describe(bank), std::string("a number from &08 to &0B (&, 0x or $ for hex)"));
    std::string why;
    CHECK(checkScalar(bank, "&0A", &why));
    CHECK(checkScalar(bank, "8", &why));
    CHECK(!checkScalar(bank, "7", &why) && why == describe(bank));
    CHECK(!checkScalar(bank, "0x0C", &why));
    const Qualifier::Field f = qualifierField(bank, 0x0A);
    CHECK_EQ(f.value, std::string("0x0a"));
    CHECK_EQ(f.text, std::string("bank 0x0a"));
}

TEST(qualifier_fields_in_the_targets_order) {
    Qualifier q;
    CHECK(!q.any() && q.describe().empty());
    q.fields.push_back(qualifierField(*find(kProgram, "bank"), 2));
    CHECK(q.any());
    CHECK_EQ(q.describe(), std::string("bank 2"));
    q.fields.push_back({"pv", "1", "pv=1"});
    CHECK_EQ(q.describe(), std::string("bank 2, pv=1"));

    calcu::machine::TargetInfo info;
    info.offers.qualifier = {{"pu", {}}, {"pv", {}}, {"bank", {}}};
    CHECK(q.fits(info));
    const std::vector<std::string> want = q.wanted(info);
    CHECK(want.size() == 3 && want[0].empty() && want[1] == "1" && want[2] == "2");
    calcu::machine::TargetInfo other;
    other.offers.qualifier = {{"bank", {}}};
    CHECK(!q.fits(other));   // pv is not a field of that target
    CHECK(Qualifier{}.wanted(info).empty());
}

} // namespace
