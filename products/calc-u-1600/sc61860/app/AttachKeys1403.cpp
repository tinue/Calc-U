#include "AttachKeys1403.hpp"

#include <algorithm>
#include <vector>

#include "Machine/Models1403.hpp"

namespace c1403 {

using calcu::debugger::attach::Tables;

namespace {

Tables makeTables() {
    using namespace calcu::debugger::attach;
    const std::vector<const char*> cpus{"sc61860"};
    // The ROM bank by the value that selects it, up to the highest of any model.
    int last = 0;
    for (const Model1403& m : models())
        if (m.board->banks) last = std::max(last, m.board->firstBank + m.board->banks - 1);
    const Table bank{{"bank", Kind::Number, static_cast<std::uint32_t>(last), {}, "bank ", 0x00, true}};
    Tables t;
    // The choices of `model` are the product's (app/Families).
    t.block = joined({{"model", Kind::Choice, 0, {}}}, commonBlockKeys());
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
