#include "app/SharpPresetKeys.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <variant>

#include "Connector/MemoryCardDefinition.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "Machine/SharpMachine.hpp"
#include "app/SharpDebugBlock.hpp"
#include "files/Files.hpp"
#include "formats/Flow.hpp"
#include "formats/Number.hpp"
#include "presets/Engine.hpp"
#include "sessions/LibraryTopics.hpp"

namespace cu1600 {

namespace {

using calcu::formats::YamlNode;
using calcu::presets::ReadContext;

constexpr const char* kHostDriveKey = "host-drive";
constexpr const char* kBusRomKey = "bus-rom";

int lineOf(const YamlNode& n, int fallback) { return n.line ? n.line : fallback; }

std::string text(const YamlNode& n) { return calcu::formats::scalarText(n); }

std::string fileNameOf(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\:");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// ---- host-drive: ----

// `{ <key>: <text> }` with only that key; the text, or nullopt with the error.
std::optional<std::string> referenceOf(const YamlNode& n, int line, const char* owner, const char* key, ReadContext& ctx) {
    if (!n.isMap() || n.map.size() != 1 || !n.find(key)) {
        ctx.error(line, std::string(owner) + ": is { " + key + ": <path> }.");
        return std::nullopt;
    }
    const std::string t = text(*n.find(key));
    if (t.empty()) {
        ctx.error(line, std::string(owner) + ": " + key + ": needs a path.");
        return std::nullopt;
    }
    return t;
}

// ---- slot-N-rom: ----

struct SlotRomValue final : calcu::presets::ProductValue {
    std::string slot;   // slot-1, slot-2
    std::string path;
    std::vector<std::uint8_t> bytes;
    int line = 0;
};

// ---- bus-rom: ----

void readBusRoms(const YamlNode& n, int line, ReadContext& ctx) {
    const bool pc1600 = ctx.model().model.value == sharp::kPC1600;
    if (!n.isSeq() || n.seq.empty()) {
        ctx.error(line, "bus-rom: is a list of ROMs, each - file: with bank: or address:.");
        return;
    }
    std::vector<sharp::BusRomRequest> roms;   // in list order
    bool ok = true;
    auto fail = [&](int at, const std::string& what) {
        ctx.error(at, "bus-rom: " + what);
        ok = false;
    };
    for (const YamlNode& item : n.seq) {
        const int at = lineOf(item, line);
        if (!item.isMap() || !item.find("file")) {
            fail(at, "each ROM needs file:.");
            continue;
        }
        bool itemOk = true;
        for (const auto& [k, v] : item.map)
            if (k != "file" && k != "bank" && k != "address" && k != "me" && k != "pv" && k != "pu") {
                fail(lineOf(v, at), "a ROM has no key " + k + "; its keys are file, bank, address, me, pv and pu.");
                itemOk = false;
            }
        if (!itemOk) continue;
        auto number = [&](const char* key, std::int64_t lo, std::int64_t hi, const std::string& expected) -> std::optional<std::int64_t> {
            const YamlNode* v = item.find(key);
            const auto x = v && v->isScalar() ? calcu::formats::parseNumber(text(*v)) : std::nullopt;
            if (!x || *x < lo || *x > hi) {
                fail(v ? lineOf(*v, at) : at, std::string(key) + ": is " + expected + ".");
                return std::nullopt;
            }
            return x;
        };
        const bool hasBank = item.find("bank"), hasAddress = item.find("address");
        if (hasBank == hasAddress) {
            fail(at, "give either bank: (the PC-1600's system bus) or address:.");
            continue;
        }
        sharp::BusRomRequest rom;
        std::size_t room = 0;
        if (hasBank) {
            if (!pc1600) {
                fail(lineOf(*item.find("bank"), at), "the " + ctx.model().model.value + " takes address:, not bank: (a bank is the PC-1600's).");
                continue;
            }
            if (item.find("me") || item.find("pv") || item.find("pu")) {
                fail(at, "me:, pv: and pu: go with address:, not bank:.");
                continue;
            }
            const auto b = number("bank", 4, 7, "a bank from 4 to 7");
            if (!b) continue;
            rom.bank = static_cast<int>(*b);
            room = 0x4000;
        } else {
            const auto a = number("address", 0, 0xFFFF, "an address from &0000 to &FFFF");
            if (!a) continue;
            rom.address = static_cast<std::uint16_t>(*a);
            room = 0x10000u - rom.address;
            bool flagsOk = true;
            for (const char* f : {"me", "pv", "pu"}) {
                if (!item.find(f)) continue;
                const auto v = number(f, 0, 1, "0 or 1");
                if (!v) {
                    flagsOk = false;
                    continue;
                }
                if (std::string(f) == "me") rom.me1 = *v == 1;
                else if (std::string(f) == "pv") rom.pv = static_cast<int>(*v);
                else rom.pu = static_cast<int>(*v);
            }
            if (!flagsOk) continue;
        }
        const YamlNode& file = *item.find("file");
        const std::string path = text(file);
        auto bytes = ctx.readFile(path, lineOf(file, at));
        if (!bytes) {
            ok = false;
            continue;
        }
        if (bytes->empty() || bytes->size() > room) {
            fail(lineOf(file, at), path + " has " + std::to_string(bytes->size()) + " bytes; " +
                                       (hasBank ? "a bank" : "the room from its address to &FFFF") + " holds 1 to " +
                                       std::to_string(room) + ".");
            continue;
        }
        rom.bytes = std::move(*bytes);
        rom.name = fileNameOf(path);
        roms.push_back(std::move(rom));
    }
    if (!ok) return;
    for (sharp::BusRomRequest& rom : roms) {   // after the places, in list order
        calcu::machine::PeripheralRequest r;
        r.place = calcu::machine::PlacePath{{calcu::machine::PlaceName{sharp::kBusRomPlace}}};
        r.peripheral = calcu::machine::PeripheralId{sharp::kBusRom};
        r.content = std::make_shared<sharp::BusRomRequest>(std::move(rom));
        ctx.addPeripheral(std::move(r));
    }
}

} // namespace

void addSharpKeywords(calcu::presets::Vocabulary& v, const SharpKeywordSetup& setup) {
    const std::function<bool()> hostFolders = setup.hostFolders;
    v.add(calcu::presets::HeaderKeyDef{
        kHostDriveKey,
        [hostFolders](const YamlNode& n, int line, ReadContext& ctx) {
            const auto folder = referenceOf(n, line, kHostDriveKey, "folder", ctx);
            if (!folder) return;
            if (hostFolders && !hostFolders()) {
                ctx.error(line, "The host drive is not available in this frontend.");
                return;
            }
            const std::string resolved = ctx.source().resolvedName(*folder);
            const std::filesystem::path p = calcu::files::toPath(resolved);
            if (!p.is_absolute()) {
                ctx.error(line, "The preset " + ctx.source().name() + " was handed over without its folder, so the folder " +
                                    *folder + " it names cannot be used.");
                return;
            }
            std::error_code ec;
            if (!std::filesystem::is_directory(p, ec)) {
                ctx.error(line, "host-drive: the folder " + resolved + " does not exist.");
                return;
            }
            calcu::machine::PeripheralRequest r;
            r.place = calcu::machine::PlacePath{{calcu::machine::PlaceName{sharp::kHostDrivePlace}}};
            r.peripheral = calcu::machine::PeripheralId{sharp::kHostDrive};
            r.content = std::make_shared<sharp::HostDriveRequest>(resolved);
            ctx.addPeripheral(std::move(r));
        }});

    for (const char* slot : {sharp::kSlot1, sharp::kSlot2}) {
        const std::string key = std::string(slot) + "-rom";
        v.add(calcu::presets::HeaderKeyDef{
            key,
            [key, slot = std::string(slot)](const YamlNode& n, int line, ReadContext& ctx) {
                const auto path = referenceOf(n, line, key.c_str(), "file", ctx);
                if (!path) return;
                auto bytes = ctx.readFile(*path, line);
                if (!bytes) return;
                auto value = std::make_shared<SlotRomValue>();
                value->slot = slot;
                value->path = *path;
                value->bytes = std::move(*bytes);
                value->line = line;
                ctx.setContentAt(calcu::machine::PlaceName{slot}, std::make_shared<sharp::SlotRomRequest>(value->bytes));
                ctx.keep(key, value);   // checkSharpHeader's
            }});
    }

    v.add(calcu::presets::HeaderKeyDef{kBusRomKey, readBusRoms});

    v.add(calcu::presets::HeaderKeyDef{
        kDebugKey,
        [](const YamlNode& n, int line, ReadContext& ctx) {
            if (auto block = readDebugBlock(n, line, ctx)) ctx.keep(kDebugKey, block);
        }});
}

void checkSharpHeader(const calcu::presets::LoadPlan& plan, ReadContext& ctx) {
    for (const char* slot : {sharp::kSlot1, sharp::kSlot2}) {
        const std::string key = std::string(slot) + "-rom";
        const auto* rom = dynamic_cast<const SlotRomValue*>(ctx.kept(key).get());
        if (!rom) continue;
        const calcu::presets::PlaceRequest* module = nullptr;
        for (const auto& r : plan.places)
            if (r.request.place.steps.size() == 1 && r.request.place.steps[0].value == slot) module = &r;
        if (!module) {
            ctx.error(rom->line, key + ": needs a module in " + slot + ".");
            continue;
        }
        const auto* d = ctx.catalogue().peripheral(module->request.peripheral);
        const auto* def = d ? dynamic_cast<const sharp::ModuleDefinitionData*>(d->productData.get()) : nullptr;
        if (!def) {
            ctx.error(std::max(rom->line, module->line), key + ": the module in " + slot + " is no ROM module.");
            continue;
        }
        MemoryCardDefinition copy = def->definition;
        std::string why;
        if (!replaceRomContent(&copy, rom->bytes, &why))
            ctx.error(std::max(rom->line, module->line), key + ": " + rom->path + ": " + why + ".");
    }
}

} // namespace cu1600
