#include "app/SharpFileKinds.hpp"

#include "app/Settings.hpp"
#include "settings/Declaration.hpp"

namespace cu1600 {

std::vector<std::string> presetExtensions() { return calcu::settings::presetSuffixes(settingsDecl().models); }

} // namespace cu1600
