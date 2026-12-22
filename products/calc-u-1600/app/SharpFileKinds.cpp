#include "app/SharpFileKinds.hpp"

#include "settings/Declaration.hpp"

namespace cu1600 {

std::vector<std::string> presetExtensions(const calcu::machine::Catalogue& catalogue) {
    std::vector<std::string> models;
    for (const calcu::machine::MachineDescriptor& m : catalogue.models()) models.push_back(m.model.value);
    return calcu::settings::presetSuffixes(models);
}

} // namespace cu1600
