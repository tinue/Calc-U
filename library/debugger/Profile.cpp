#include "debugger/Profile.hpp"
#include <algorithm>

namespace calcu::debugger {

std::vector<Profile::Entry> Profile::top(std::size_t n) const {
    std::vector<Entry> all;
    for (const auto& c : counter_.cells())   // in key order, which breaks the ties
        if (c.exec) all.push_back(Entry{c.target, c.address, c.exec, c.space, c.bank});
    std::stable_sort(all.begin(), all.end(), [](const Entry& a, const Entry& b) { return a.count > b.count; });
    if (all.size() > n) all.resize(n);
    return all;
}

std::size_t Profile::distinct() const {
    const auto cells = counter_.cells();
    return static_cast<std::size_t>(std::count_if(cells.begin(), cells.end(), [](const auto& c) { return c.exec > 0; }));
}

} // namespace calcu::debugger
