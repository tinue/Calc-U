#include "app/SharpMediaKinds.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Connector/BatteryCardInstance.hpp"
#include "Connector/MemoryCardCatalog.hpp"
#include "Connector/MemoryCardDefinition.hpp"
#include "Connector/SoftwareDefinedCard.hpp"
#include "FileIO.hpp"
#include "MediaKinds1403.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "Machine/SharpMediaPlaces.hpp"
#include "files/Files.hpp"
#include "formats/Yaml.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "media/Header.hpp"

namespace cu1600 {

namespace media = calcu::media;
using media::FileOut;
using media::MediumCodec;
using media::ReadOutcome;

namespace {

// ── Battery-backed module (`.module.yaml`, version 1) ─────────────────────

bool switchOf(const MemoryCardDefinition& d, bool* on) {
    bool has = false;
    *on = false;
    for (const Region& r : d.regions)
        for (std::uint32_t b = 0; b < r.banking.bankCount; ++b) {
            const RegionContent& c = r.contentForBank(b);
            has = has || c.hasWriteProtect;
            *on = *on || (c.hasWriteProtect && c.writeProtected);
        }
    return has;
}

class CardCodec final : public MediumCodec {
public:
    explicit CardCodec(std::string bundledDir) : m_bundledDir(std::move(bundledDir)) {}

    ReadOutcome read(const std::string& bytes, const Companion&) const override {
        MemoryCardDefinition def;
        std::string error;
        if (!parseMemoryCardDefinition(bytes, &def, &error)) return ReadOutcome::unreadableFor(error);
        ReadOutcome r;
        r.info.formatVersion = static_cast<int>(kCardFormatVersion);
        r.info.name = def.moduleName;
        r.info.description = def.description;
        r.info.insertNotice = def.insertNotice;
        r.info.menuSort = def.menuSort;
        if (!def.battery) {   // a module that is not a medium: plugged, never saved
            r.status = ReadOutcome::Status::NotMedium;
            r.problem = "It is not a battery-backed module.";
            r.info.content = std::make_shared<sharp::ModuleContent>(std::move(def));
            return r;
        }
        r.status = ReadOutcome::Status::Read;
        r.info.isTemplate = def.isTemplate;
        r.info.hasWriteProtect = switchOf(def, &r.info.writeProtected);
        r.info.content = std::make_shared<sharp::ModuleContent>(std::move(def));
        return r;
    }

    std::vector<FileOut> write(const Write& w, std::string& problem) const override {
        const auto* module = dynamic_cast<const sharp::ModuleContent*>(w.content.get());
        if (!module) {
            problem = "It is not a memory module.";
            return {};
        }
        // Spliced into the file it came from; without one (a module
        // the machine control plugged in by its name), into its bundled file.
        std::optional<std::string> source = w.source;
        if (!source) source = bundledText(module->definition.moduleName);
        if (!source) {
            problem = "There is no module file to save it from.";
            return {};
        }
        const SoftwareDefinedCard card(module->definition);
        std::string text, error;
        if (!spliceBatteryCardInstance(*source, w.name, module->definition.moduleName,
                                       formatBatteryCardInitialContentBlock(card.debugBankCount(), card.debugImage()),
                                       &text, &error, w.savedAt, w.asTemplate, w.writeProtected)) {
            problem = error;
            return {};
        }
        return {FileOut{"", text}};
    }

private:
    std::optional<std::string> bundledText(const std::string& moduleName) const {
        for (const MemoryCardCatalogEntry& e : scanMemoryCardDirectory(m_bundledDir, nullptr)) {
            if (e.definition.moduleName != moduleName) continue;
            std::vector<std::uint8_t> bytes;
            if (readWholeFile(calcu::files::toPath(e.filePath), &bytes)) return std::string(bytes.begin(), bytes.end());
        }
        return std::nullopt;
    }
    std::string m_bundledDir;
};

const MemoryCardDefinition* definitionOf(const calcu::machine::PeripheralDescriptor& d) {
    const auto* data = dynamic_cast<const sharp::ModuleDefinitionData*>(d.productData.get());
    return data ? &data->definition : nullptr;
}

} // namespace

std::vector<media::KindDecl> mediaKinds(const std::string& bundledDir, calcu::machine::Catalogue& catalogue,
                                        const std::string& floppiesDir, const std::string& cassettesDir) {
    static const media::FloppyCodec floppyCodec("Calc-U-1600");
    static const media::CassetteCodec cassetteCodec("Calc-U-1600");
    static const c1403::RamCardCodec ramCardCodec("Calc-U-1600");
    // One card codec per bundled folder (a test's own, the product's).
    static std::vector<std::unique_ptr<CardCodec>> cardCodecs;
    cardCodecs.push_back(std::make_unique<CardCodec>(bundledDir));

    media::KindDecl module;
    module.id = kModuleKind;
    module.label = "memory module";
    module.suffix = kModuleFileSuffix;
    module.folder = calcu::settings::Folder::Modules;
    module.bundledFolder = bundledDir;
    module.codec = cardCodecs.back().get();
    module.heldBy = media::HeldBy::ModuleSlot;
    module.isMedium = [](const calcu::machine::PeripheralDescriptor& d) {
        const MemoryCardDefinition* def = definitionOf(d);
        return def && def->battery;
    };
    calcu::machine::Catalogue* cat = &catalogue;
    module.moduleRequest = [cat](const media::MediumInfo& info,
                                 const calcu::machine::PlacePath& place) -> std::optional<calcu::machine::PeripheralRequest> {
        const auto* content = dynamic_cast<const sharp::ModuleContent*>(info.content.get());
        if (!content) return std::nullopt;
        const calcu::machine::PeripheralId id{content->definition.moduleName};
        if (!cat->peripheral(id)) cat->addPeripheral(sharp::moduleDescriptor(content->definition));   // a saved instance
        calcu::machine::PeripheralRequest r;
        r.place = place;
        r.peripheral = id;
        // A new object per request: the machine takes the card out of it,
        // and the media part finds the binding by it.
        r.content = std::make_shared<sharp::ModuleContent>(content->definition);
        return r;
    };

    module.fitsPinOut = [](const media::MediumInfo& info, const calcu::machine::PinOutId& pinOut) {
        const auto* content = dynamic_cast<const sharp::ModuleContent*>(info.content.get());
        if (!content) return false;
        for (CardHost h : content->definition.compatibleHosts) {   // the module's hosts, as moduleDescriptor()
            const char* p = h == CardHost::PC1600Slot1   ? sharp::kPC1600Slot1PinOut
                            : h == CardHost::PC1600Slot2 ? sharp::kPC1600Slot2PinOut
                                                         : sharp::kPC1500SlotPinOut;
            if (pinOut.value == p) return true;
        }
        return false;
    };

    media::KindDecl floppy = media::floppyKind(floppyCodec, floppiesDir);   // the Sharp pocket floppy (CE-1600F, CE-140F)

    media::KindDecl cassette = media::cassetteKind(cassetteCodec, cassettesDir);   // the tapes of a CE-150, CE-1600P or CE-126P

    return {module, floppy, cassette, c1403::ramCardKind(ramCardCodec, bundledDir)};
}

media::ModuleListing moduleListing() {
    media::ModuleListing l;
    l.label = [](const calcu::machine::PeripheralDescriptor& d) { return d.name.empty() ? d.id.value : d.name; };
    l.tooltip = [](const calcu::machine::PeripheralDescriptor& d) -> std::optional<std::string> {
        const MemoryCardDefinition* def = definitionOf(d);
        if (!def || def->description.empty()) return std::nullopt;
        return def->description;
    };
    return l;
}

} // namespace cu1600
