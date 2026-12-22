#include "app/SharpDapProduct.hpp"

#include "Debug/AttachKeys.hpp"
#include "Debug/ProgramLoader.hpp"
#include "DapLoad1403.hpp"
#include "app/Families.hpp"
#include "app/Settings.hpp"
#include "harness/DisplayText.hpp"
#include "harness/SessionValue.hpp"

namespace cu1600 {

namespace {

using calcu::machine::DebugTargetId;

// The qualifier of a listing with these values of the 1600's listing keys
// ("bank", "me", "pu", "pv"), as the keys take them ("3a", "1").
calcu::debugger::Qualifier listingKey(std::initializer_list<std::pair<const char*, const char*>> values) {
    calcu::debugger::Qualifier q;
    for (const auto& [name, value] : values)
        if (const auto* key = calcu::debugger::attach::find(debug::attach::kListingKeys, name))
            q.fields.push_back(calcu::debugger::attach::qualifierField(*key, std::string(value)));
    return q;
}

// Where each ROM image is seen, as the published sources' headers say
// (PC-1500-ROM, PC-1600-ROM `disasm/`): the PC-1500's system ROM at C000;
// the CE-150's at A000 with PV = 0 and the CE-158's halves at 8000 with
// PV = 1 and PU = 0 (low) or 1 (high), on the LH5801 or the PC-1600's
// LH5803; the PC-1600's ROMs by the Z-80's page bank (P0-B0 page A, P1-B0
// page B bank 0, P1-B3 page B bank 3a and the hidden P1-B3B bank 3b, P2-B6
// page C bank 6, the CE-1600P's banks 4 and 5 page B) and the LH5803's at
// C000.
std::vector<calcu::dap::RomPlacement> romPlacements() {
    const DebugTargetId lh5801{"LH5801"}, z80{"SC7852"}, lh5803{"LH5803"};
    std::vector<calcu::dap::RomPlacement> list;
    for (const char* v : {"A01", "A03", "A04"})
        list.push_back({std::string("PC-1500_") + v + ".ROM", 0, 0, {lh5801}, 0xC000, {}});
    list.push_back({"CE-150.ROM", 0, 0, {lh5801, lh5803}, 0xA000, listingKey({{"pv", "0"}})});
    list.push_back({"CE-158.ROM", 0, 0x2000, {lh5801, lh5803}, 0x8000, listingKey({{"pu", "0"}, {"pv", "1"}})});
    list.push_back({"CE-158.ROM", 0x2000, 0x2000, {lh5801, lh5803}, 0x8000, listingKey({{"pu", "1"}, {"pv", "1"}})});
    for (const char* rev : {"new", "old"}) {
        const std::string r = rev;
        list.push_back({"PC1600-P0-B0-" + r + ".bin", 0, 0, {z80}, 0x0000, listingKey({{"bank", "0"}})});
        list.push_back({"PC1600-P1-B0-" + r + ".bin", 0, 0, {z80}, 0x4000, listingKey({{"bank", "0"}})});
        list.push_back({"PC1600-P1-B3-" + r + ".bin", 0, 0, {z80}, 0x4000, listingKey({{"bank", "3a"}})});
        list.push_back({"PC1600-P1-B3B-" + r + ".bin", 0, 0, {z80}, 0x4000, listingKey({{"bank", "3b"}})});
        list.push_back({"PC1600-P2-B6-" + r + ".bin", 0, 0, {z80}, 0x8000, listingKey({{"bank", "6"}})});
        list.push_back({"PC1600-P1-B4-CE1600P-" + r + ".bin", 0, 0, {z80}, 0x4000, listingKey({{"bank", "4"}})});
        list.push_back({"PC1600-P1-B5-CE1600P-OR-F-" + r + ".bin", 0, 0, {z80}, 0x4000, listingKey({{"bank", "5"}})});
        list.push_back({"PC1600-LH5803-C000-FFFF-" + r + ".bin", 0, 0, {lh5803}, 0xC000, {}});
    }
    for (calcu::dap::RomPlacement& p : c1403::romPlacements1403()) list.push_back(std::move(p));
    return list;
}

} // namespace

calcu::dap::DapProduct sharpDapProduct(const c1403::DisplayFont1403& font) {
    calcu::dap::DapProduct p;
    p.prefix = "c1600";
    p.prefixAliases = {"c1403"};
    p.name = "Calc-U-1600";
    p.version = CALCU1600_VERSION;   // APP_VERSION of the Qt build (CMake)
    p.defaultPort = Settings::kDefaultDapPort;
    p.keys = familyAttachKeys();
    p.cpus = {{"lh5801", DebugTargetId{"LH5801"}}, {"z80", DebugTargetId{"SC7852"}}, {"lh5803", DebugTargetId{"LH5803"}},
              {"sc61860", DebugTargetId{"SC61860"}}};
    p.loadProgram = [](calcu::machine::Machine& m, const calcu::debugger::LoadRequest& r, calcu::debugger::SourceMap& map,
                       const calcu::debugger::BankMatch& match, const calcu::debugger::CodePeek& peek) {
        return isSc61860(m.model()) ? c1403::loadProgram1403(m, r, map, match, peek) : debug::loadProgram(m, r, map, match, peek);
    };
    p.romPlacements = romPlacements();
    p.refuseProgram = [](const calcu::machine::ModelId& m, const calcu::sessions::Value& program) -> std::optional<std::string> {
        if (isSc61860(m) || !program.find("slot")) return std::nullopt;
        return "Bad \"slot\": not a key of \"program\": the loader places code by the machine's MODE, the program area TITLE "
               "selects, and the address. Set MODE / TITLE on the calculator first.";
    };
    // {on, rows, indicators: [{name, brightness}], notText}, as the
    // harness's `display-text` replies with --json.
    const c1403::DisplayFont1403* glyphs = &font;
    p.displayText = [glyphs](calcu::machine::Machine& m, const calcu::machine::DisplayOutput& d) {
        return calcu::harness::toSessionValue(calcu::harness::displayTextValue(familyDisplayText(m, d, *glyphs)));
    };
    return p;
}

} // namespace cu1600
