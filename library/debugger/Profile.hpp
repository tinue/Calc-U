#pragma once
#include "debugger/ExecutionCounter.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// The profile (`profile on|off|report`): while on, how often each address
// of each target was carried out, by space and by the bank switched in
// there (a banked address names a cell of one bank only). A view on the
// run control's execution counter, which the coverage shares.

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
    explicit Profile(ExecutionCounter& c) : counter_(c) {}
    void setOn(bool on) { counter_.setUser(ExecutionCounter::Profile, on); }
    bool on() const { return counter_.user(ExecutionCounter::Profile); }
    void count(std::size_t target, std::size_t space, std::optional<std::uint32_t> bank, std::uint64_t address) {
        counter_.executed(target, space, bank, address);
    }
    void clear() { counter_.clear(); }
    // The `n` most frequent, the most first; equal counts by target, space,
    // bank (none first) and address.
    std::vector<Entry> top(std::size_t n) const;
    std::size_t distinct() const;   // the cells carried out at least once

private:
    ExecutionCounter& counter_;
};

} // namespace calcu::debugger
