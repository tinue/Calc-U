#include "DapProduct1403.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "AttachKeys1403.hpp"
#include "Product1403.hpp"
#include "Sc61Listing.hpp"
#include "Program/ProgramFile.hpp"
#include "Program/ProgramLoader.hpp"
#include "Program/ProgramMemory.hpp"
#include "dap/DapJson.hpp"
#include "files/Files.hpp"
#include "formats/Number.hpp"
#include "harness/Reply.hpp"
#include "machine/Machine.hpp"

namespace c1403 {

using calcu::debugger::Listing;
using calcu::debugger::ListingLine;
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
    std::string unread;
    const std::optional<std::vector<std::uint8_t>> bytes = calcu::files::readBytes(calcu::files::toPath(req.bin), &unread);
    if (!bytes) {
        r.error = "can't read " + req.bin + ": " + unread;
        return r;
    }
    const std::string name = calcu::files::plainFileName(req.bin);
    const program::ProgramFile file = program::read(*bytes, program::Wanted::Code, memory->basic());

    // The listing first: code without a header and without an "address"
    // goes to the listing's lowest address (the source's ORG), so one
    // launch configuration serves any program.
    Listing listing;
    const bool haveListing = (!req.listing.empty() || !req.symbols.empty()) &&
                             calcu::debugger::loadListingWithSymbols(listingFormats1403(), req.listing, req.source, req.symbols,
                                                                     &listing, &r.warnings);
    std::optional<std::uint16_t> address;
    if (req.hasAddress) address = static_cast<std::uint16_t>(req.address);
    else if (file.kind != program::Kind::TapeCode && haveListing && !listing.lines.empty()) {
        std::uint16_t lowest = listing.lines.front().addr;
        for (const ListingLine& l : listing.lines) lowest = std::min(lowest, l.addr);
        address = lowest;
    }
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

    // The entry: the request's (an address, or a symbol of the listing -- a
    // name the listing defines wins over reading it as a number), else the
    // listing's ENTRY if it lies in the loaded range, else the load address.
    const auto symbol = [&](const std::string& s, std::uint16_t* v) {
        const auto it = haveListing ? listing.symbols.find(s) : listing.symbols.end();
        if (it == listing.symbols.end()) return false;
        *v = it->second;
        return true;
    };
    std::uint16_t entry = 0;
    if (req.hasEntry) {
        r.entry = req.entry;
    } else if (!req.entrySymbol.empty()) {
        const auto parsed = calcu::formats::parseNumber(req.entrySymbol);
        if (symbol(req.entrySymbol, &entry)) r.entry = entry;
        else if (parsed && *parsed >= 0 && *parsed <= 0xFFFF) r.entry = static_cast<std::uint16_t>(*parsed);
        else {
            r.error = "\"entry\": " + req.entrySymbol + " is neither a symbol of the listing nor an address";
            return r;
        }
    } else if (symbol("ENTRY", &entry) && entry >= r.lo && entry <= r.hi) {
        r.entry = entry;
    } else {
        if (symbol("ENTRY", &entry))
            r.warnings.push_back("ENTRY is outside the loaded range, so the program starts at its load address");
        r.entry = r.lo;
    }
    // BASIC's CALL runs it (PC-1403-Ref BASIC: CALL <address>, with bank 0B in).
    r.callCommand = program::codeAdvice(*memory, r.entry, r.hi).callCommand;

    // The listing and symbols bind to the loaded range; symbols alone too.
    if (haveListing) {
        const std::string& bound = req.listing.empty() ? req.symbols.front() : req.listing;
        r.binding = map.addLoaded(req.thread, std::move(listing), req.key, r.lo, r.hi, bound);
        const int bad = map.verify(r.binding, match, peek);
        if (bad > 0)
            r.warnings.push_back(std::to_string(bad) + " listing lines don't match the loaded bytes -- is the listing from this build?");
    }
    r.ok = true;
    return r;
}

namespace {

// Where each ROM image is seen (PC-1403-ROM `disasm/pc1403h/`: the mask
// ROM at 0000, the banks at 4000-7FFF by the latch 08-0B; Models1403: the
// PC-1401's and PC-1421's BASIC ROM at 8000).
std::vector<calcu::dap::RomPlacement> romPlacements() {
    const calcu::machine::DebugTargetId cpu{"SC61860"};
    const calcu::debugger::attach::Key* bank = calcu::debugger::attach::find(attachKeys1403().listing, "bank");
    std::vector<calcu::dap::RomPlacement> list;
    for (const char* file : {"PC1403-INTROM.bin", "PC1401-CPU.bin", "PC1421-CPU.bin"}) list.push_back({file, 0, 0, {cpu}, 0x0000, {}});
    for (const char* file : {"PC1401-BASIC.bin", "PC1421-BASIC.bin"}) list.push_back({file, 0, 0, {cpu}, 0x8000, {}});
    const char* const banks[] = {"PC1403-BANK08.bin", "PC1403-BANK09.bin", "PC1403-BANK0A.bin", "PC1403-BANK0B.bin"};
    for (std::uint32_t i = 0; i < 4; ++i) {
        calcu::debugger::Qualifier key;
        if (bank) key.fields.push_back(calcu::debugger::attach::qualifierField(*bank, 0x08 + i));
        list.push_back({banks[i], 0, 0, {cpu}, 0x4000, key});
    }
    return list;
}

} // namespace

calcu::dap::DapProduct dapProduct1403(const calcu::harness::GlyphFont& font) {
    calcu::dap::DapProduct p;
    p.prefix = "c1403";
    p.name = std::string(kProductName);
    p.defaultPort = kDefaultDapPort;
    p.keys = &attachKeys1403();
    p.cpus = {{"sc61860", calcu::machine::DebugTargetId{"SC61860"}}};
    p.listings = &listingFormats1403();
    p.loadProgram = loadProgram1403;
    p.romPlacements = romPlacements();
    // {on, rows, indicators: [{name, brightness}], notText}, as the
    // harness's `display-text` replies with --json, written by the
    // harness's own serialiser.
    const calcu::harness::GlyphFont* glyphs = &font;
    p.displayText = [glyphs](calcu::machine::Machine& m, const calcu::machine::DisplayOutput& d) {
        const calcu::harness::DisplayText text = readDisplay(d, *glyphs, m.descriptor()).value_or(calcu::harness::DisplayText{});
        const std::string json = calcu::harness::writeJson(calcu::harness::displayTextValue(text));
        const std::optional<calcu::sessions::Value> v = calcu::dap::parseJson(json);
        return v ? *v : calcu::sessions::Value(calcu::sessions::Value::Object{});
    };
    return p;
}

} // namespace c1403
