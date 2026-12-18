// placesOfSource (presets/SourceModules): a source's .mem, .mem1 and .mem2 in
// the slots a model gives for them, and the refusals, on the test machines.
#include "TestHarness.hpp"
#include "TestMachines.hpp"
#include "presets/SourceModules.hpp"

using namespace calcu::presets;
namespace machine = calcu::machine;
namespace mt = calcu::machine::test;

namespace {

// On test-seg, whose names "module" and "printer" stand for the test
// peripherals; the printer does not fit slot-1.
std::string places(const SourceModules& m, std::span<const SourceSlot> slots) {
    const SourceSlots s{"Calc-U-Test", mt::kSeg, slots,
                        [](const machine::Catalogue& cat, std::string_view name) -> const machine::PeripheralDescriptor* {
                            if (name == "module") return cat.peripheral(mt::kModule);
                            return name == "printer" ? cat.peripheral(mt::kPrinter) : nullptr;
                        }};
    const SourcePlaces p = placesOfSource(m, s, mt::testCatalogue());
    if (const auto* why = std::get_if<std::string>(&p)) return *why;
    std::string out;
    for (const auto& r : std::get<0>(p)) out += r.place.steps.front().value + "=" + r.peripheral.value + ";";
    return out;
}

const std::vector<SourceSlot> kOne{{&SourceModules::mem, machine::PlaceName{"slot-1"}}};
const std::vector<SourceSlot> kTwo{{&SourceModules::mem1, machine::PlaceName{"slot-1"}},
                                   {&SourceModules::mem2, machine::PlaceName{"aux"}}};

} // namespace

TEST(source_modules_go_into_the_models_slots) {
    CHECK_EQ(places({"module", "", ""}, kOne), std::string("slot-1=test-module;"));
    CHECK_EQ(places({"", "module", ""}, kTwo), std::string("slot-1=test-module;"));
    CHECK_EQ(places({"", "", "printer"}, kTwo), std::string("aux=test-printer;"));
    CHECK_EQ(places({"", "module", "printer"}, kTwo), std::string("slot-1=test-module;aux=test-printer;"));
    CHECK_EQ(places({}, kTwo), std::string());
    CHECK_EQ(places({}, {}), std::string());
}

TEST(source_modules_refused) {
    CHECK_EQ(places({"module", "", ""}, kTwo), std::string("The test-seg takes .mem1 and .mem2, not the source's .mem."));
    CHECK_EQ(places({"", "", "module"}, kOne), std::string("The test-seg takes .mem, not the source's .mem1 or .mem2."));
    CHECK_EQ(places({"", "module", ""}, {}), std::string("The test-seg takes no memory module (the source's .mem1)."));
    CHECK_EQ(places({"", "gadget", ""}, kTwo),
             std::string("The source's .mem1 names gadget, a module Calc-U-Test does not have."));
    const std::string fit = places({"", "printer", ""}, kTwo);
    CHECK(fit.rfind("The source's .mem1 names the ", 0) == 0);
    CHECK(fit.find(", which does not fit slot-1 of the test-seg.") != std::string::npos);
}
