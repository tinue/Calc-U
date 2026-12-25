#include "machine/ProgramMachines.hpp"

#include "machine/Names.hpp"

namespace calcu::machine {

std::string modelOfMachineName(std::string_view name) {
    std::string model;
    for (const char c : name) model += (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
    if (model.rfind("PC", 0) == 0 && model.size() > 2 && model[2] != '-') model.insert(2, "-");
    return model;
}

std::string wrongMachine(std::string_view program, const std::vector<std::string>& machines, const MachineDescriptor& running) {
    if (machines.empty()) return {};
    std::vector<std::string> models;
    for (const std::string& m : machines) {
        models.push_back(modelOfMachineName(m));
        if (sameIgnoringCase(models.back(), running.model.value) || sameIgnoringCase(models.back(), running.regionalOf.value)) return {};
    }
    return std::string(program) + " is for the " + listText(models) + "; this is a " + running.model.value + ".";
}

} // namespace calcu::machine
