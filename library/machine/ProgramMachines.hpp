#pragma once
#include "machine/Descriptor.hpp"
#include <string>
#include <string_view>
#include <vector>

// The machines an assembled program is for: cuasm's `.machine` names
// (`pc1500a`, `pc1403h`), each one model. A program that names none says
// nothing about its machine.

namespace calcu::machine {

// The model a `.machine` name stands for, as the catalogues spell it
// ("pc1500a" → "PC-1500A").
std::string modelOfMachineName(std::string_view name);

// Why `program` (its file name) does not load on `running`: it names
// machines and `running` is none of them, nor a regional version of one. ""
// when it loads, or names none.
std::string wrongMachine(std::string_view program, const std::vector<std::string>& machines, const MachineDescriptor& running);

} // namespace calcu::machine
