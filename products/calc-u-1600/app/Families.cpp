#include "app/Families.hpp"

#include <algorithm>
#include <map>
#include <string_view>
#include <utility>

#include "AttachKeys1403.hpp"
#include "Debug/AttachKeys.hpp"
#include "Faceplates1403.hpp"
#include "LcdLayout1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/Models1403.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "Machine/SharpRoms.hpp"
#include "SharpRomReader.hpp"
#include "app/KeyLayout/Faceplates.hpp"
#include "app/LcdLayout.hpp"
#include "app/SharpDisplayLines.hpp"
#include "app/SharpPresetKeys.hpp"
#include "app/SharpTraceRecorder.hpp"
#include "app/SharpTyping.hpp"

namespace cu1600 {

using namespace calcu::machine;
namespace attach = calcu::debugger::attach;

bool isSc61860(const ModelId& m) { return c1403::modelOf(m.value) != nullptr; }

// ── The catalogue and the ROMs ──────────────────────────────────────────

namespace {

const Catalogue& sc61860Catalogue(Models models) {
    return models == Models::All ? c1403::harnessCatalogue() : c1403::catalogue();
}

Catalogue joined(Models which) {
    const Catalogue& sc = sc61860Catalogue(which);
    std::vector<MachineDescriptor> models = sharp::sharpCatalogue().models();
    models.insert(models.end(), sc.models().begin(), sc.models().end());
    std::vector<PeripheralDescriptor> peripherals = sharp::sharpCatalogue().peripherals();
    for (const PeripheralDescriptor& p : sc.peripherals()) {
        const auto same = std::find_if(peripherals.begin(), peripherals.end(),
                                       [&](const PeripheralDescriptor& o) { return o.id == p.id; });
        if (same == peripherals.end()) peripherals.push_back(p);
        else same->fits.insert(same->fits.end(), p.fits.begin(), p.fits.end());   // the host drive
    }
    return Catalogue(std::move(models), std::move(peripherals));
}

} // namespace

const Catalogue& familiesCatalogue(Models models) {
    static const Catalogue drawn = joined(Models::Drawn), all = joined(Models::All);
    return models == Models::All ? all : drawn;
}

calcu::roms::LookupResult lookUpRoms(const calcu::roms::Bundle& bundle, Models models) {
    static const sharp::SharpRomReader reader;
    calcu::roms::FullSet set = sharp::fullRomSet();
    calcu::roms::FullSet more = calcu::roms::fullSet(sc61860Catalogue(models));
    const auto append = [](auto& to, auto& from) { to.insert(to.end(), from.begin(), from.end()); };
    append(set.files, more.files);
    append(set.catalogueErrors, more.catalogueErrors);
    // The host drive is a user of both lists.
    for (calcu::roms::NeededBy& u : more.users)
        if (std::find(set.users.begin(), set.users.end(), u) == set.users.end()) set.users.push_back(std::move(u));
    return calcu::roms::lookUp(set, bundle, &reader, calcu::roms::RomPolicy::PerModel);
}

// ── The debugger ────────────────────────────────────────────────────────

namespace {

// `own` with every model of the product as the choices of `model`.
attach::Tables withEveryModel(attach::Tables own) {
    static const std::vector<const char*> models = [] {
        std::vector<const char*> out;
        for (const MachineDescriptor& m : familiesCatalogue(Models::All).models()) out.push_back(m.model.value.c_str());
        return out;
    }();
    for (attach::Key& k : own.block)
        if (std::string_view(k.name) == "model") k.choices = models;
    return own;
}

} // namespace

attach::TablesOf familyAttachKeys() {
    static const attach::Tables sharpKeys = withEveryModel(debug::attach::kTables);
    static const attach::Tables sc61860Keys = withEveryModel(c1403::attachKeys1403());
    return [](const ModelId& m) -> const attach::Tables& { return isSc61860(m) ? sc61860Keys : sharpKeys; };
}

std::unique_ptr<calcu::debugger::TraceRecorder> makeTraceRecorder(Machine& m) {
    // The button's file is named after the model: "PC-1500A" gives CALCU1500A_TRACE.bin.
    const std::string& model = m.model().value;
    const std::string file = "CALCU" + (model.starts_with("PC-") ? model.substr(3) : model) + "_TRACE.bin";
    return isSc61860(m.model()) ? c1403::makeTraceRecorder1403(m, file) : makeSharpTraceRecorder(m, file);
}

// ── The display ─────────────────────────────────────────────────────────

calcu::harness::DisplayText familyDisplayText(Machine& m, const DisplayOutput& o, const c1403::DisplayFont1403& font) {
    if (isSc61860(m.model())) return c1403::readDisplay(o, font, m.descriptor()).value_or(calcu::harness::DisplayText{});
    return displayTextNow(m, o);
}

const calcu::shell::FaceplateLayout& faceplateLayout(const ModelId& model) {
    if (const auto* l = c1403::faceplateLayout(model)) return *l;
    return KeyLayout::layoutFor(model);
}

const char* faceplateArt(const ModelId& model) {
    if (const char* art = c1403::faceplateArt(model)) return art;
    static const std::map<std::string_view, const char*> art{{sharp::kPC1500, "pc1500.webp"},
                                                             {sharp::kPC1500D, "pc1500d.webp"},
                                                             {sharp::kPC1501, "pc1501.webp"},
                                                             {sharp::kPC1600, "pc1600.webp"}};
    const auto it = art.find(model.value);
    return it == art.end() ? "pc1500A.webp" : it->second;
}

const calcu::shell::DotMatrixLayout& lcdLayout(const ModelId& model) {
    if (const auto* l = c1403::lcd::layoutFor(model)) return *l;
    return lcd::layoutFor(model);
}

std::optional<ScreenSizeMm> screenSize(const ModelId& model) {
    if (isSc61860(model)) return std::nullopt;
    return sharpScreenSize(model);
}

// ── The machines ────────────────────────────────────────────────────────

FamilyMachines::FamilyMachines(const Catalogue& catalogue, std::shared_ptr<const std::vector<std::uint8_t>> hostDriveRom,
                               DeviceLibrary* devices)
    : m_catalogue(catalogue), m_sharp(catalogue, std::move(hostDriveRom)), m_sc61860(catalogue), m_devices(devices) {}

calcu::startup::ProductMachines::FromFile FamilyMachines::peripheralFromFile(const std::string& path) {
    if (!m_devices) return ProductMachines::peripheralFromFile(path);
    DeviceLibrary::Loaded l = m_devices->add(path);
    return {std::move(l.id), std::move(l.problem)};
}

calcu::startup::ProductMachines& FamilyMachines::of(const ModelId& m) {
    if (isSc61860(m)) return m_sc61860;
    return m_sharp;
}
const calcu::startup::ProductMachines& FamilyMachines::of(const ModelId& m) const {
    if (isSc61860(m)) return m_sc61860;
    return m_sharp;
}

BuildResult FamilyMachines::Builder::build(const BuildRequest& r, const Catalogue& c) {
    return m_of.of(r.model).builder().build(r, c);
}
calcu::startup::MachinePlan FamilyMachines::builtInDefault(const ModelId& m) { return of(m).builtInDefault(m); }
calcu::pacing::PacingProfile FamilyMachines::pacingProfile(const ModelId& m) const { return of(m).pacingProfile(m); }
int FamilyMachines::soundRate(const ModelId& m) const { return of(m).soundRate(m); }
Seconds FamilyMachines::readinessBound(const ModelId& m) const { return of(m).readinessBound(m); }
PeripheralRequest FamilyMachines::carried(const PlugEntry& e, Machine& m) { return of(m.model()).carried(e, m); }
void FamilyMachines::addRoms(PeripheralRequest& r) const { m_sharp.addRoms(r); }   // the host drive's, the only one

// ── Typing and presets ──────────────────────────────────────────────────

const calcu::typing::TypingProduct& familyTyping() {
    class Typing final : public calcu::typing::TypingProduct {
    public:
        const calcu::typing::TypingProfile* profile(const ModelId& m) const override { return of(m).profile(m); }
        const calcu::typing::KeyboardMap* keyboardMap(const ModelId& m) const override { return of(m).keyboardMap(m); }
        bool typesText() const override { return true; }

    private:
        const calcu::typing::TypingProduct& of(const ModelId& m) const {
            if (isSc61860(m)) return m_sc61860;
            return typingProduct();
        }
        c1403::Typing1403 m_sc61860;
    };
    static const Typing kTyping;
    return kTyping;
}

calcu::presets::ModelRules& FamilyPresetRules::forModel(const ModelId& m) {
    if (isSc61860(m)) return m_sc61860.forModel(m);
    return m_sharp.forModel(m);
}

void FamilyPresetRules::addKeywords(calcu::presets::Vocabulary& v) { addSharpKeywords(v, familyAttachKeys()); }

} // namespace cu1600
