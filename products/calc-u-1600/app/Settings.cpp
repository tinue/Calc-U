#include "app/Settings.hpp"

#include <map>

#include "Machine/Models1403.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "app/Families.hpp"
#include "settings/Startup.hpp"

namespace cu1600 {

namespace cs = calcu::settings;

namespace {

cs::ProductDecl makeDecl() {
    cs::ProductDecl d;
    d.productName = "Calc-U-1600";
    for (const auto& m : sharpModels()) d.models.push_back(m.value);
    d.fallbackModel = "PC-1500A";
    const calcu::machine::Catalogue& catalogue = familiesCatalogue(Models::Drawn);
    for (const auto& g : catalogue.groups()) {
        std::vector<std::string>& group = d.modelGroups.emplace_back();
        for (const auto& m : g.models) group.push_back(m.value);
    }
    d.keys.push_back(cs::family::startupModel());
    d.keys.push_back(cs::family::startupLastModel());
    for (std::size_t i = 0; i < d.modelGroups.size(); ++i)
        if (d.modelGroups[i].size() > 1)
            d.keys.push_back(cs::family::defaultModel(d.modelGroups[i], catalogue.groups()[i].byDefault.value));
    for (const auto& m : catalogue.models()) {
        if (m.variants.size() < 2) continue;
        std::vector<std::string> variants;
        for (const auto& v : m.variants) variants.push_back(v.id.value);
        d.keys.push_back(cs::family::rom(m.model.value, variants, m.defaultVariant->value));
    }
    // A fresh install starts each group with its bundled startup preset: its
    // printer and modules, the RAM card without which a model shows only `*`,
    // the answer to the ROM's question whether to clear the memory. A group
    // that needs none of them has none (Model1403::startupPreset).
    std::map<std::string, std::string> startup{
        {"PC-1500", "examples:pc1500/startup/default-pc1500.pc1500"},
        {"PC-1600", "examples:pc1600/startup/default-pc1600.pc1600"}};
    for (const c1403::Model1403& m : c1403::models())
        if (*m.startupPreset) startup.emplace(m.group, m.startupPreset);
    for (const auto& group : d.modelGroups) {
        const auto it = startup.find(catalogue.model(calcu::machine::ModelId{group.front()})->group.value);
        d.keys.push_back(cs::family::presetFor(group, it == startup.end() ? std::string() : it->second));
    }
    // The settings files of 1.0.0 have the startup presets in one folder, and
    // one of its own for the PC-1500A.
    d.renamedPresets = {{"examples:startup/default-pc1500.pc1500", startup.at("PC-1500")},
                        {"examples:startup/default-pc1500a.pc1500a", startup.at("PC-1500")},
                        {"examples:startup/default-pc1600.pc1600", startup.at("PC-1600")},
                        {"examples:startup/default-pc1403.pc1403", startup.at("PC-1403")},
                        {"examples:startup/default-pc1360.pc1360", startup.at("PC-1360")}};
    // Not the serial port files: programs know them by their path in the save folder.
    d.folders = {{cs::Folder::Modules, "Memory modules", "saved module contents"},
                 {cs::Folder::RamCards, "RAM cards", "saved card contents"},
                 {cs::Folder::Floppies, "Floppies", "disk images"},
                 {cs::Folder::Cassettes, "Cassettes", "recorded tapes"},
                 {cs::Folder::Screenshots, "Screenshots", "pictures of the machine"},
                 {cs::Folder::Traces, "Traces", "recorded instructions"},
                 {cs::Folder::Devices, "Devices", "compiled devices"}};
    d.keys.push_back(cs::family::saveFolder());
    d.keys.push_back(cs::family::traceMaxFileSizeMb());
    d.keys.push_back(cs::family::soundVolume());
    d.keys.push_back(cs::family::appLogLevel());

    d.keys.push_back(cs::family::dapEnabled());
    d.keys.push_back(cs::family::dapPort(Settings::kDefaultDapPort));

    d.keys.push_back(cs::family::openFolder(openFolderKind(OpenFolder::Samples)));
    for (cs::KeyDecl& k : cs::family::programFolders()) d.keys.push_back(std::move(k));
    for (OpenFolder f : {OpenFolder::HostDrive1600, OpenFolder::HostDrive1500, OpenFolder::HostDrive1403})
        d.keys.push_back(cs::family::openFolder(openFolderKind(f)));
    // Up to 1.2.3 one key served the PC-1600 and the SC61860 models.
    d.splitFolders = {{"host-drive", {openFolderKind(OpenFolder::HostDrive1600), openFolderKind(OpenFolder::HostDrive1403)}}};
    for (cs::KeyDecl& k : cs::family::windowPlace("", Settings::kDefaultWindowWidth, Settings::kDefaultWindowHeight))
        d.keys.push_back(std::move(k));
    for (cs::KeyDecl& k : cs::family::paperWindow()) d.keys.push_back(std::move(k));
    d.keys.push_back(cs::family::settingsSection());
    return d;
}

} // namespace

const cs::ProductDecl& settingsDecl() {
    static const cs::ProductDecl decl = makeDecl();
    return decl;
}

const std::vector<calcu::machine::ModelId>& sharpModels() {
    static const std::vector<calcu::machine::ModelId> models = [] {
        std::vector<calcu::machine::ModelId> out;
        for (const auto& m : familiesCatalogue(Models::Drawn).models()) out.push_back(m.model);
        return out;
    }();
    return models;
}

std::optional<calcu::machine::ModelId> sharpModel(const std::string& name) {
    for (const auto& m : sharpModels())
        if (name == m.value) return m;
    return std::nullopt;
}

const char* openFolderKind(OpenFolder folder) {
    switch (folder) {
        case OpenFolder::Samples: return "presets";
        case OpenFolder::HostDrive1600: return "host-drive-1600";
        case OpenFolder::HostDrive1500: return "host-drive-1500";
        case OpenFolder::HostDrive1403: return "host-drive-1403";
    }
    return "presets";
}

OpenFolder hostDriveFolder(const calcu::machine::ModelId& model) {
    if (isSc61860(model)) return OpenFolder::HostDrive1403;
    return model.value == sharp::kPC1600 ? OpenFolder::HostDrive1600 : OpenFolder::HostDrive1500;
}

void Settings::setStartupModelPreference(const std::string& pref) {
    const auto* group = m_file.product().groupOf(pref);
    if (group && group->size() > 1) m_file.set("default-model", group->front(), pref == m_file.product().defaultOf(*group) ? "" : pref);
    m_file.set("startup", "model", group ? group->front() : pref);
}

calcu::machine::ModelId Settings::startupModel() const {
    return calcu::machine::ModelId{cs::startupModel(m_file)};
}

} // namespace cu1600
