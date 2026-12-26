#pragma once
#include <algorithm>
#include <map>
#include <string>
#include <vector>

// The models of the product, written by hand: the one list a new model is
// added to in the tests. every_model_is_the_catalogue compares it with the
// catalogue and the settings, so a model that is missing in either, or that
// came in by mistake, fails there; every other test loops over the catalogue
// or over this list.

namespace cu1600::test {

struct EveryModel {
    const char* id;
    const char* group;
    const char* extension;       // its presets'
    const char* startupPreset;   // a fresh install's for its group, under examples:; empty: none
};

inline constexpr EveryModel kEveryModel[] = {
    {"PC-1500", "PC-1500", ".pc1500", "pc1500/startup/default-pc1500.pc1500"},
    {"PC-1500A", "PC-1500", ".pc1500a", "pc1500/startup/default-pc1500.pc1500"},
    {"PC-1500D", "PC-1500", ".pc1500d", "pc1500/startup/default-pc1500.pc1500"},
    {"PC-1501", "PC-1500", ".pc1501", "pc1500/startup/default-pc1500.pc1500"},
    {"PC-1600", "PC-1600", ".pc1600", "pc1600/startup/default-pc1600.pc1600"},
    {"PC-1403H", "PC-1403", ".pc1403h", "pc1403/startup/default-pc1403.pc1403"},
    {"PC-1403", "PC-1403", ".pc1403", "pc1403/startup/default-pc1403.pc1403"},
    {"PC-1401", "PC-1401", ".pc1401", ""},
    {"PC-1402", "PC-1401", ".pc1402", ""},
    {"PC-1421", "PC-1421", ".pc1421", ""},
    {"PC-1360", "PC-1360", ".pc1360", "pc1360/startup/default-pc1360.pc1360"},
    {"PC-1261", "PC-1261", ".pc1261", ""},
    {"PC-1460", "PC-1460", ".pc1460", "pc1460/startup/default-pc1460.pc1460"},
    {"PC-1350", "PC-1350", ".pc1350", ""},
    {"PC-1350J", "PC-1350", ".pc1350j", ""},
    {"PC-1475", "PC-1475", ".pc1475", "pc1475/startup/default-pc1475.pc1475"},
};

// The models of each group, both in ascending order, as the settings and the
// model picker have them.
inline std::vector<std::vector<std::string>> everyGroup() {
    std::map<std::string, std::vector<std::string>> byName;
    for (const EveryModel& m : kEveryModel) byName[m.group].push_back(m.id);
    std::vector<std::vector<std::string>> out;
    for (auto& [name, models] : byName) {
        std::sort(models.begin(), models.end());
        out.push_back(models);
    }
    return out;
}

} // namespace cu1600::test
