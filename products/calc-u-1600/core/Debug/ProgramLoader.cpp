#include "ProgramLoader.hpp"

#include <optional>
#include <utility>
#include <variant>

#include "../Loaders.hpp"
#include "../Machine/SharpProductKinds.hpp"
#include "../MachineCodeFile.hpp"
#include "../PC1500/PC1500MachineCodeLoader.hpp"
#include "files/Files.hpp"
#include "Listing/ListingFormats.hpp"
#include "machine/Machine.hpp"

namespace debug {

using calcu::debugger::Listing;
using calcu::debugger::LoadRequest;
using calcu::debugger::LoadResult;

LoadResult loadProgram(calcu::machine::Machine& machine, const LoadRequest& req, calcu::debugger::SourceMap& map,
                       const calcu::debugger::BankMatch& match, const calcu::debugger::CodePeek& peek) {
    LoadResult r;
    sharp::LoaderMemory* memory = sharp::loaders::memoryOf(machine);
    if (!memory) {
        r.error = "No machine is running.";
        return r;
    }
    const bool pc1600 = memory->pc1600();
    std::string unread;
    const std::optional<std::vector<uint8_t>> read =
        req.image ? req.image : calcu::files::readBytes(calcu::files::toPath(req.bin), &unread);
    if (!read) {
        r.error = "can't read " + req.bin + ": " + unread;
        return r;
    }
    const std::vector<uint8_t>& bytes = *read;
    const machinecode::File file = machinecode::readFile(bytes);

    // The listing first: a headerless file without an "address" loads at the
    // listing's lowest address.
    std::optional<Listing> listing = calcu::debugger::requestListing(listingFormats(), req, &r.warnings);
    std::optional<uint32_t> address;
    if (req.hasAddress) address = req.address;
    else if (file.header == machinecode::File::Header::None && listing) address = calcu::debugger::lowestAddress(*listing);

    // Build & Load's rules: a header length mismatch still loads, the
    // request's address overrides, the CPU is the one the launch
    // configuration names (the toolchain knows it -- the one caller that
    // does), LH5803 code goes to the Z-80's 8000-FFFF, and the PC-1600
    // target follows the machine's MODE and TITLE like every other load.
    sharp::loaders::CodeRequest request;
    request.address = address;
    if (file.lengthMismatch) request.length = file.payload.size();
    if (pc1600) request.cpu = req.thread == 2 ? machinecode::Cpu::LH5803 : machinecode::Cpu::Z80;
    const sharp::loaders::CodePlan planned = sharp::loaders::planCode(*memory, bytes, request);
    if (planned.needsAddress()) {   // the loader's refusal, with the hint
        r.error = sharp::loaders::refusal(req.bin, planned.refusal) + " Give \"address\", or a \"listing\" whose lowest "
                                                                     "line with bytes is where it goes.";
        return r;
    }
    if (!planned.holds()) {
        r.error = sharp::loaders::refusal(req.bin, planned.refusal);
        return r;
    }
    const auto written = sharp::loaders::loadCode(*memory, bytes, request);
    if (const std::string* refused = std::get_if<std::string>(&written)) {
        r.error = sharp::loaders::refusal(req.bin, *refused);
        return r;
    }
    const machinecode::LoadPlan& plan = planned.plan;
    const machinecode::PC1600State& state = planned.state;
    const uint32_t addr = plan.addr;
    r.lo = uint16_t(addr);
    r.hi = uint16_t(addr + plan.len - 1);
    const std::optional<uint16_t> autorun = file.autorunAddr ? std::optional<uint16_t>(uint16_t(file.autorunAddr)) : std::nullopt;
    if (!calcu::debugger::resolveEntry(req, listing ? &*listing : nullptr, autorun, &r)) return r;

    // How BASIC starts it.
    uint32_t ramStart = 0, ramEnd = 0;
    if (!pc1600) pc1500UserRam(*memory, &ramStart, &ramEnd);
    // advice() starts at r.entry (the `entry` override, the header's
    // auto-run address, or the load address): CALL, with the plan's bank
    // (slot 2, or a header bank), for main-CPU code; XCALL (an LH5803
    // address) for the PC-1600's LH5803.
    const bool lh5803 = req.thread == 2;
    r.callCommand = machinecode::advice(planned.target, plan.slot, plan.bank, lh5803 ? plan.addr : plan.busAddr, plan.len, r.entry,
                                        ramStart, ramEnd, state,
                                        lh5803 ? machinecode::Cpu::LH5803 : machinecode::Cpu::Z80)
                        .callCommand;

    if (listing) calcu::debugger::bindListing(req, std::move(*listing), map, match, peek, &r);
    r.ok = true;
    return r;
}

} // namespace debug
