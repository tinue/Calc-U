#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <vector>

// The profile (`profile on|off|report`): while on, how often each address
// of each target was carried out, by space and by the bank switched in
// there (a banked address names a cell of one bank only).

namespace calcu::debugger {

class Profile {
public:
    struct Entry {
        std::size_t target = 0;
        std::uint64_t address = 0;
        std::uint64_t count = 0;
        std::size_t space = 0;                 // the target's code space for instructions
        std::optional<std::uint32_t> bank;     // none: not banked, or the target does not say
    };
    void setOn(bool on) { on_ = on; }
    bool on() const { return on_; }
    void count(std::size_t target, std::size_t space, std::optional<std::uint32_t> bank, std::uint64_t address) {
        ++counts_[Key{target, space, bank, address}];
    }
    void clear() { counts_.clear(); }
    // The `n` most frequent, the most first; equal counts by target, space,
    // bank (none first) and address.
    std::vector<Entry> top(std::size_t n) const;
    std::size_t distinct() const { return counts_.size(); }

private:
    using Key = std::tuple<std::size_t, std::size_t, std::optional<std::uint32_t>, std::uint64_t>;
    bool on_ = false;
    std::map<Key, std::uint64_t> counts_;
};

} // namespace calcu::debugger
