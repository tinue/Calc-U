#include "settings/Startup.hpp"
#include <algorithm>

namespace calcu::settings {

std::string startupModel(const SettingsFile& settings) {
    const ProductDecl& product = settings.product();
    const std::string model = settings.text("startup", "model");
    if (product.isModel(model)) return model;
    const std::string last = settings.text("startup", "last-model");
    if (product.isModel(last)) return last;
    return product.fallbackModel;
}

std::string startupModel(const SettingsFile& settings, const std::vector<std::string>& runnable) {
    const ProductDecl& product = settings.product();
    auto runs = [&](const std::string& m) { return std::find(runnable.begin(), runnable.end(), m) != runnable.end(); };
    for (const std::string& m : {settings.text("startup", "model"), settings.text("startup", "last-model"),
                                 product.fallbackModel})
        if (product.isModel(m) && runs(m)) return m;
    return runnable.empty() ? product.fallbackModel : runnable.front();
}

std::string startupPreset(const SettingsFile& settings, std::string_view model) {
    return settings.text("preset", model);
}

std::string defaultModel(const SettingsFile& settings, std::string_view model) {
    const std::vector<std::string>* group = settings.product().groupOf(model);
    if (!group) return std::string(model);
    const std::string set = settings.text("default-model", group->front());
    return set.empty() ? group->back() : set;
}

std::string startupRom(const SettingsFile& settings, std::string_view model) {
    return settings.text("rom", model);
}

} // namespace calcu::settings
