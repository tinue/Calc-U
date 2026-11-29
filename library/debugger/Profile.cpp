#include "debugger/Profile.hpp"
#include <algorithm>

namespace calcu::debugger {

std::vector<Profile::Entry> Profile::top(std::size_t n) const {
    std::vector<Entry> all;
    all.reserve(counts_.size());
    for (const auto& [k, c] : counts_)
        all.push_back(Entry{std::get<0>(k), std::get<3>(k), c, std::get<1>(k), std::get<2>(k)});
    std::stable_sort(all.begin(), all.end(), [](const Entry& a, const Entry& b) { return a.count > b.count; });
    if (all.size() > n) all.resize(n);
    return all;
}

} // namespace calcu::debugger
