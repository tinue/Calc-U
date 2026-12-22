#pragma once
#include "settings/SettingsFile.hpp"
#include <string>
#include <string_view>
#include <vector>

// The startup keys.

namespace calcu::settings {

// [startup] model when it names a model of the product; with `last` (also
// for a value that is neither) [startup] last-model; when that is
// not a model of the product either, the product's fallback model.
std::string startupModel(const SettingsFile& settings);
// The same among the models that can run (`runnable`, in catalogue order):
// the first of setting, last-model and fallback model that is in it, else
// its first model; with none, the fallback model. Reads only.
std::string startupModel(const SettingsFile& settings, const std::vector<std::string>& runnable);
// [preset] <model>: the value that names the model's startup preset; empty
// means that no startup preset is set.
std::string startupPreset(const SettingsFile& settings, std::string_view model);
// The default model of the group `model` is in: [default-model], else the
// group's most powerful model. A model in no group is its own.
std::string defaultModel(const SettingsFile& settings, std::string_view model);
// [rom] <model>: the variant the model starts in; empty: its default variant.
std::string startupRom(const SettingsFile& settings, std::string_view model);

} // namespace calcu::settings
