#include "debugger/Profile.hpp"
#include <algorithm>

namespace calcu::debugger {

ProfileReport profileReport(const ExecutionCounter& counter, std::size_t n) {
    ProfileReport r;
    for (const auto& c : counter.cells())   // in key order, which breaks the ties
        if (c.exec) r.top.push_back(c);
    r.distinct = r.top.size();
    std::stable_sort(r.top.begin(), r.top.end(), [](const auto& a, const auto& b) { return a.exec > b.exec; });
    if (r.top.size() > n) r.top.resize(n);
    return r;
}

} // namespace calcu::debugger
