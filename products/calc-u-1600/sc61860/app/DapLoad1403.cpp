#include "DapLoad1403.hpp"

#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "AttachKeys1403.hpp"
#include "Machine/Models1403.hpp"
#include "Program/ProgramFile.hpp"
#include "Program/ProgramLoader.hpp"
#include "Program/ProgramMemory.hpp"
#include "files/Files.hpp"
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

// Where each ROM image is seen (Calc-U-SDK `machines/*/disasm/`), from every
// model's ROM versions, a file that several have once: the CPU's mask ROM at
// 0000, one BASIC ROM at 8000, several banks at 4000-7FFF by the latch.
std::vector<calcu::dap::RomPlacement> romPlacements1403() {
    const calcu::machine::DebugTargetId cpu{"SC61860"};
    const calcu::debugger::attach::Key& bank = *calcu::debugger::attach::find(attachKeys1403().listing, "bank");
    std::vector<calcu::dap::RomPlacement> list;
    std::set<std::string> placed;
    const auto place = [&](const std::string& file, std::uint16_t address, calcu::debugger::Qualifier key = {}) {
        if (placed.insert(file).second) list.push_back({file, 0, 0, {cpu}, address, std::move(key)});
    };
    for (const Model1403& m : models())
        for (const calcu::machine::VariantDescriptor& version : *m.roms) {
            const std::vector<calcu::machine::RomEntry>& roms = version.roms;
            place(roms[0].fileName, 0x0000);
            if (roms.size() == 2) place(roms[1].fileName, 0x8000);
            else
                for (std::uint32_t i = 1; i < roms.size(); ++i)
                    place(roms[i].fileName, 0x4000, {{calcu::debugger::attach::qualifierField(bank, m.board->firstBank + i - 1)}});
        }
    return list;
}

} // namespace c1403
