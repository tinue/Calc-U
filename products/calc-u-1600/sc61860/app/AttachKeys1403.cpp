#include "AttachKeys1403.hpp"

#include <vector>

namespace c1403 {

using calcu::debugger::attach::Tables;

namespace {

Tables makeTables() {
    using namespace calcu::debugger::attach;
    const std::vector<const char*> cpus{"sc61860"};
    // The ROM bank by the value that selects it: the PC-1403's latch 08-0B, the PC-1460's
    // 00-03, the PC-1360's and the PC-1475's register 00-07.
    const Table bank{{"bank", Kind::Number, 0x0B, {}, "bank ", 0x00, true}};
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
