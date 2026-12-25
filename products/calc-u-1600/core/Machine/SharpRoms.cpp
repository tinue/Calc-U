#include "Machine/SharpRoms.hpp"

#include <algorithm>
#include <filesystem>

#include "../Connector/MemoryCardCatalog.hpp"
#include "../FileIO.hpp"
#include "../SharpRomReader.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "files/Files.hpp"

using namespace calcu::machine;

namespace sharp {

namespace {

bool isModuleFile(const std::string& name) {
    const std::string_view suffix = kModuleFileSuffix;
    return name.size() > suffix.size() && name.ends_with(suffix);
}

const RomEntry& hostDriveEntry() {
    return sharpCatalogue().peripheral(PeripheralId{kHostDrive})->roms.at(0);
}

} // namespace

const calcu::roms::FullSet& fullRomSet() {
    static const calcu::roms::FullSet set = [] {
        // The CE-502B and the CE-157: module definitions with their ROM
        // bytes, from PC-1500-ROM (modules/*.card.yaml; roms/fetch_roms.sh).
        const calcu::roms::FullSetEntry modules[] = {
            {RomEntry{"CE-502B.module.yaml", RomEncoding::Text, 16384, ContentUnit::Bytes, "7c7af4b7adab69b5e75297bc1c3d7279"},
             {calcu::roms::NeededBy{PeripheralId{"CE-502B"}, std::nullopt}}},
            {RomEntry{"CE-157.module.yaml", RomEncoding::Text, 4096, ContentUnit::Bytes, "5d4a04ca8d33cfbb21db8cd45b5a8f4f"},
             {calcu::roms::NeededBy{PeripheralId{"CE-157"}, std::nullopt}}}};
        calcu::roms::FullSet s = calcu::roms::fullSet(sharpCatalogue(), std::span(modules));
        const std::string hostDrive = hostDriveEntry().fileName;
        std::erase_if(s.files, [&](const calcu::roms::FullSetEntry& f) { return f.entry.fileName == hostDrive; });
        return s;
    }();
    return set;
}

calcu::roms::LookupResult lookUpRoms(const calcu::roms::Bundle& bundle) {
    static const SharpRomReader reader;
    return calcu::roms::lookUp(fullRomSet(), bundle, &reader, calcu::roms::RomPolicy::PerModel);
}

bool isFullSetFile(std::string_view fileName) {
    const auto& files = fullRomSet().files;
    return std::any_of(files.begin(), files.end(), [&](const auto& f) { return f.entry.fileName == fileName; });
}

std::vector<RomSetModule> romSetModules(const calcu::roms::RomSet& roms) {
    std::vector<RomSetModule> out;
    for (const std::string& name : roms.fileNames()) {
        if (!isModuleFile(name)) continue;
        const auto* bytes = roms.bytes(name);
        RomSetModule m{name, std::string(bytes->begin(), bytes->end()), {}};
        std::string error;
        if (!parseMemoryCardDefinition(m.text, &m.definition, &error)) continue;   // not reachable: the lookup read it
        out.push_back(std::move(m));
    }
    return out;
}

std::optional<RomSetModule> romSetModule(const calcu::roms::RomSet& roms, const std::string& moduleName) {
    for (RomSetModule& m : romSetModules(roms))
        if (m.definition.moduleName == moduleName) return std::move(m);
    return std::nullopt;
}

int addModuleDefinitions(Catalogue& catalogue, const calcu::roms::RomSet& roms) {
    int added = 0;
    for (const RomSetModule& m : romSetModules(roms)) {
        if (catalogue.peripheral(PeripheralId{m.definition.moduleName})) continue;
        catalogue.addPeripheral(moduleDescriptor(m.definition));
        ++added;
    }
    return added;
}

std::optional<std::vector<std::uint8_t>> readHostDriveRom(const std::vector<std::string>& folders,
                                                          std::string* problem) {
    const std::string& file = hostDriveEntry().fileName;
    std::string why;
    for (const std::string& folder : folders) {
        if (folder.empty()) continue;
        std::vector<std::uint8_t> bytes;
        std::error_code ec;
        const std::filesystem::path p = calcu::files::toPath(folder) / calcu::files::toPath(file);
        if (!std::filesystem::is_regular_file(p, ec)) {
            if (why.empty()) why = calcu::files::fromPathNative(p) + " is not there" + (ec ? ": " + ec.message() : std::string()) + ".";
            continue;
        }
        if (readWholeFile(p, &bytes)) return bytes;
        why = calcu::files::fromPathNative(p) + " cannot be read.";
    }
    if (problem) *problem = why.empty() ? "no folder to read " + file + " from." : why;
    return std::nullopt;
}

} // namespace sharp
