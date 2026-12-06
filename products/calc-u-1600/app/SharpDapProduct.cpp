#include "app/SharpDapProduct.hpp"

#include "Debug/AttachKeys.hpp"
#include "Debug/Listing/ListingFormats.hpp"
#include "Debug/ProgramLoader.hpp"
#include "app/Settings.hpp"
#include "app/SharpDisplayLines.hpp"
#include "dap/DapJson.hpp"
#include "harness/DisplayText.hpp"

namespace cu1600 {

namespace {

calcu::dap::DapProduct make() {
    calcu::dap::DapProduct p;
    p.prefix = "c1600";
    p.name = "Calc-U-1600";
    p.defaultPort = Settings::kDefaultDapPort;
    p.keys = &debug::attach::kTables;
    using calcu::machine::DebugTargetId;
    p.cpus = {{"lh5801", DebugTargetId{"LH5801"}}, {"z80", DebugTargetId{"SC7852"}}, {"lh5803", DebugTargetId{"LH5803"}}};
    p.listings = &debug::listingFormats();
    p.loadProgram = debug::loadProgram;
    p.refuseProgram = [](const calcu::sessions::Value& program) -> std::optional<std::string> {
        if (!program.find("slot")) return std::nullopt;
        return "Bad \"slot\": not a key of \"program\": the loader places code by the machine's MODE, the program area TITLE "
               "selects, and the address. Set MODE / TITLE on the calculator first.";
    };
    // {on, rows, indicators: [{name, brightness}], notText}, as the
    // harness's `display-text` replies with --json, written by the harness's
    // own serialiser.
    p.displayText = [](calcu::machine::Machine& m, const calcu::machine::DisplayOutput& d) {
        const std::string json = calcu::harness::writeJson(calcu::harness::displayTextValue(displayTextNow(m, d)));
        const std::optional<calcu::sessions::Value> v = calcu::dap::parseJson(json);
        return v ? *v : calcu::sessions::Value(calcu::sessions::Value::Object{});
    };
    return p;
}

} // namespace

const calcu::dap::DapProduct& sharpDapProduct() {
    static const calcu::dap::DapProduct kProduct = make();
    return kProduct;
}

} // namespace cu1600
