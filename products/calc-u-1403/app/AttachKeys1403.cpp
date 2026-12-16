#include "AttachKeys1403.hpp"

#include <string>
#include <vector>

#include "Machine/Catalogue1403.hpp"

namespace c1403 {

using calcu::debugger::attach::Tables;

namespace {

// Every model of the product, the harness's PC-1421 too: a host that
// cannot run one refuses it when the set-up builds it.
const std::vector<const char*>& modelChoices() {
    static const std::vector<std::string> names = [] {
        std::vector<std::string> out;
        for (const calcu::machine::MachineDescriptor& m : harnessCatalogue().models()) out.push_back(m.model.value);
        return out;
    }();
    static const std::vector<const char*> choices = [] {
        std::vector<const char*> out;
        for (const std::string& n : names) out.push_back(n.c_str());
        return out;
    }();
    return choices;
}

Tables makeTables() {
    using namespace calcu::debugger::attach;
    const std::vector<const char*> cpus{"sc61860"};
    // The ROM bank by the value that selects it: the PC-1403's latch 08-0B, the PC-1360's register 00-07.
    const Table bank{{"bank", Kind::Number, 0x0B, {}, "bank ", 0x00, true}};
    Tables t;
    t.block = joined({{"model", Kind::Choice, 0, modelChoices()}}, commonBlockKeys());
    t.program = commonProgramKeys(cpus);
    t.listing = joined(commonListingKeys(cpus), bank);
    t.symbol = joined(commonSymbolKeys(cpus), bank);
    return t;
}

} // namespace

const Tables& attachKeys1403() {
    static const Tables kTables = makeTables();
    return kTables;
}

} // namespace c1403
