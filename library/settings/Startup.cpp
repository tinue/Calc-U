#include "settings/Startup.hpp"
#include <algorithm>

namespace calcu::settings {

std::string startupModel(const SettingsFile& settings) {
    const ProductDecl& product = settings.product();
    const std::string model = settings.text("startup", "model");
    if (product.isModel(model)) return defaultModel(settings, model);
    const std::string last = settings.text("startup", "last-model");
    if (product.isModel(last)) return last;
    return product.fallbackModel;
}

std::string startupModel(const SettingsFile& settings, const std::vector<std::string>& runnable) {
    const ProductDecl& product = settings.product();
    auto runs = [&](const std::string& m) { return std::find(runnable.begin(), runnable.end(), m) != runnable.end(); };
    const std::string set = settings.text("startup", "model");
    for (const std::string& m : {product.isModel(set) ? defaultModel(settings, set) : set, settings.text("startup", "last-model"),
                                 product.fallbackModel})
        if (product.isModel(m) && runs(m)) return m;
    return runnable.empty() ? product.fallbackModel : runnable.front();
}

std::string startupPreset(const SettingsFile& settings, std::string_view model) {
    return settings.text("preset", settings.product().groupKey(model));
}

std::string defaultModel(const SettingsFile& settings, std::string_view model) {
    const std::vector<std::string>* group = settings.product().groupOf(model);
    if (!group || group->size() == 1) return std::string(model);
    const std::string set = settings.text("default-model", settings.product().groupKey(model));
    return std::find(group->begin(), group->end(), set) != group->end() ? set : settings.product().defaultOf(*group);
}

std::string startupRom(const SettingsFile& settings, std::string_view model) {
    return settings.text("rom", model);
}

} // namespace calcu::settings
