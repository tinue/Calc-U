#include "presets/SourceModules.hpp"

#include <algorithm>

namespace calcu::presets {

namespace {

struct Directive {
    const char* text;
    std::string SourceModules::*module;
};
constexpr Directive kDirectives[] = {
    {".mem", &SourceModules::mem}, {".mem1", &SourceModules::mem1}, {".mem2", &SourceModules::mem2}};

void join(std::string& list, const char* word, const char* text) { list += (list.empty() ? "" : word) + std::string(text); }

} // namespace

SourcePlaces placesOfSource(const SourceModules& m, std::string_view productName, const machine::ModelId& model,
                            const SourceSlots& s, const machine::Catalogue& c) {
    std::vector<machine::PeripheralRequest> out;
    const auto slotOf = [&](const Directive& d) {
        return std::find_if(s.takes.begin(), s.takes.end(), [&](const SourceSlot& x) { return x.module == d.module; });
    };
    std::string taken, others, named;   // `named`: the source's among the others
    for (const Directive& d : kDirectives) {
        if (slotOf(d) != s.takes.end()) {
            join(taken, " and ", d.text);
            continue;
        }
        join(others, " or ", d.text);
        if (!(m.*d.module).empty()) join(named, " and ", d.text);
    }
    if (!named.empty()) {
        if (taken.empty()) return "The " + model.value + " takes no memory module (the source's " + named + ").";
        return "The " + model.value + " takes " + taken + ", not the source's " + others + ".";
    }
    for (const Directive& d : kDirectives) {
        const std::string& name = m.*d.module;
        if (name.empty()) continue;
        const machine::PlaceName& slot = slotOf(d)->place;
        const std::string names = "The source's " + std::string(d.text) + " names ";
        const machine::PeripheralDescriptor* module = s.find(c, name);
        if (!module) return names + name + ", a module " + std::string(productName) + " does not have.";
        const auto place = c.place(model, slot);
        if (!place || std::find(place->fitting.begin(), place->fitting.end(), module->id) == place->fitting.end())
            return names + "the " + module->name + ", which does not fit " + slot.value + " of the " + model.value + ".";
        machine::PeripheralRequest r;
        r.place = machine::PlacePath{{slot}};
        r.peripheral = module->id;
        out.push_back(std::move(r));
    }
    return out;
}

} // namespace calcu::presets
