#pragma once
#include "debugger/ExecutionCounter.hpp"
#include <cstddef>
#include <vector>

// The profile (`profile on|off|report`): the run control's execution
// counter while its user Profile is on, which the coverage shares; a
// banked address names a cell of one bank only.

namespace calcu::debugger {

struct ProfileReport {
    // The `n` cells carried out most often, the most first; equal counts by
    // target, space, bank (none first) and address.
    std::vector<ExecutionCounter::Cell> top;
    std::size_t distinct = 0;   // the cells carried out at least once
};
ProfileReport profileReport(const ExecutionCounter&, std::size_t n);

} // namespace calcu::debugger
