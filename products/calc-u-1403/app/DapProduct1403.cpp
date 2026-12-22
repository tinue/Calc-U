#include "DapProduct1403.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "AttachKeys1403.hpp"
#include "Product1403.hpp"
#include "Program/ProgramFile.hpp"
#include "Program/ProgramLoader.hpp"
#include "Program/ProgramMemory.hpp"
#include "files/Files.hpp"
#include "harness/SessionValue.hpp"
#include "machine/Machine.hpp"

namespace c1403 {

using calcu::debugger::Listing;
using calcu::debugger::LoadRequest;
using calcu::debugger::LoadResult;

LoadResult loadProgram1403(calcu::machine::Machine& machine, const LoadRequest& req, calcu::debugger::SourceMap& map,
                           const calcu::debugger::BankMatch& match, const calcu::debugger::CodePeek& peek) {
    LoadResult r;
    ProgramMemory* memory = calcu::machine::first<ProgramMemory>(machine);
    if (!memory) {
        r.error = "This machine takes no program.";
        return r;
    }
    const std::optional<std::vector<std::uint8_t>> bytes = calcu::debugger::requestBytes(req, &r.error);
    if (!bytes) return r;
    const std::string name = calcu::files::plainFileName(req.bin);
    const program::ProgramFile file = program::read(*bytes, program::Wanted::Code, memory->basic());

    // The listing first: code without a header and without an "address"
    // goes to the listing's lowest address.
    std::optional<Listing> listing = calcu::debugger::requestListing(req, &r.warnings);
    std::optional<std::uint16_t> address;
    if (req.hasAddress) address = static_cast<std::uint16_t>(req.address);
    else if (file.kind != program::Kind::Code && listing) address = calcu::debugger::lowestAddress(*listing);
    if (!file.refusal.empty()) {
        r.error = name + ": " + file.refusal;
        return r;
    }
    if (!program::codeAddress(file, address)) {
        r.error = name + ": Machine code without a header needs the address it goes to. Give \"address\", or a "
                         "\"listing\" whose lowest line with bytes is where it goes.";
        return r;
    }
    const program::Loaded loaded = program::loadFile(*memory, *bytes, program::Wanted::Code, address);
    if (!loaded.ok) {
        r.error = name + ": " + loaded.refusal;
        return r;
    }
    r.lo = loaded.start;
    r.hi = loaded.end;

    if (!calcu::debugger::resolveEntry(req, listing ? &*listing : nullptr, loaded.entry, &r)) return r;
    // BASIC's CALL runs it (PC-1403-Ref BASIC: CALL <address>, with bank 0B in).
    r.callCommand = "CALL " + program::hex(r.entry);

    if (listing) calcu::debugger::bindListing(req, std::move(*listing), map, match, peek, &r);
    r.ok = true;
    return r;
}

namespace {

// Where each ROM image is seen (Calc-U-SDK `machines/*/disasm/`): the mask
// ROMs at 0000; the PC-1403's banks at 4000-7FFF by the latch 08-0B, the
// PC-1360's by its register 0-7 (both ROM versions: version 2 has its own
// files only for the banks that differ); Models1403: the PC-1401's and
// PC-1421's BASIC ROM at 8000.
std::vector<calcu::dap::RomPlacement> romPlacements() {
    const calcu::machine::DebugTargetId cpu{"SC61860"};
    const calcu::debugger::attach::Key& bank = *calcu::debugger::attach::find(attachKeys1403().listing, "bank");
    std::vector<calcu::dap::RomPlacement> list;
    for (const char* file : {"PC1403-INTROM.bin", "PC1401-CPU.bin", "PC1421-CPU.bin", "PC1360-CPU.bin"})
        list.push_back({file, 0, 0, {cpu}, 0x0000, {}});
    for (const char* file : {"PC1401-BASIC.bin", "PC1421-BASIC.bin"}) list.push_back({file, 0, 0, {cpu}, 0x8000, {}});
    const char* const banks[] = {"PC1403-BANK08.bin", "PC1403-BANK09.bin", "PC1403-BANK0A.bin", "PC1403-BANK0B.bin"};
    for (std::uint32_t i = 0; i < 4; ++i) {
        const calcu::debugger::Qualifier key{{calcu::debugger::attach::qualifierField(bank, 0x08 + i)}};
        list.push_back({banks[i], 0, 0, {cpu}, 0x4000, key});
    }
    for (std::uint32_t i = 0; i < 8; ++i) {
        const calcu::debugger::Qualifier key{{calcu::debugger::attach::qualifierField(bank, i)}};
        list.push_back({"PC1360-BANK" + std::to_string(i) + ".bin", 0, 0, {cpu}, 0x4000, key});
        if (i != 6) list.push_back({"PC1360V2-BANK" + std::to_string(i) + ".bin", 0, 0, {cpu}, 0x4000, key});
    }
    return list;
}

} // namespace

calcu::dap::DapProduct dapProduct1403(const DisplayFont1403& font) {
    calcu::dap::DapProduct p;
    p.prefix = "c1403";
    p.name = std::string(kProductName);
    p.version = CALCU1403_VERSION;   // APP_VERSION (CMake)
    p.defaultPort = kDefaultDapPort;
    p.keys = calcu::debugger::attach::forEveryModel(attachKeys1403());
    p.cpus = {{"sc61860", calcu::machine::DebugTargetId{"SC61860"}}};
    p.loadProgram = loadProgram1403;
    p.romPlacements = romPlacements();
    // {on, rows, indicators: [{name, brightness}], notText}, as the
    // harness's `display-text` replies with --json.
    const DisplayFont1403* glyphs = &font;
    p.displayText = [glyphs](calcu::machine::Machine& m, const calcu::machine::DisplayOutput& d) {
        const calcu::harness::DisplayText text = readDisplay(d, *glyphs, m.descriptor()).value_or(calcu::harness::DisplayText{});
        return calcu::harness::toSessionValue(calcu::harness::displayTextValue(text));
    };
    return p;
}

} // namespace c1403
