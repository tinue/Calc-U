#pragma once
#include <optional>
#include <string>
#include <vector>

#include <cstdint>

namespace calcu::machine {
class DebugTarget;
struct TargetInfo;
}

// What the bank state must be for a listing's binding or a breakpoint to
// hold: values for some of a debug target's qualifier fields (its
// offers.qualifier), each with the text a message shows for it ("bank 3",
// "pv=1"). Built from a configuration by the product's attach keys
// (AttachKeys.hpp); the target decides whether it holds
// (DebugTarget::qualifierMatches).

namespace calcu::debugger {

struct Qualifier {
    struct Field {
        std::string name;    // a qualifier field of the target ("bank")
        std::string value;   // one of its values ("3")
        std::string text;    // as a message reads it ("bank 3")
        bool operator==(const Field&) const = default;
    };
    std::vector<Field> fields;

    bool any() const { return !fields.empty(); }
    // The texts joined by ", "; "" without fields.
    std::string describe() const;
    // The values in the order of the target's qualifier fields, "" for a
    // field left free; a field the target does not have is left out.
    std::vector<std::string> wanted(const calcu::machine::TargetInfo& target) const;
    // Whether every field is one of the target's.
    bool fits(const calcu::machine::TargetInfo& target) const;
    // Whether it holds for code at `address` now: no field, or every field
    // one of the target's and the target says so (qualifierMatches).
    bool holds(const calcu::machine::DebugTarget& target, std::uint64_t address) const;
    // Why it can never hold for code at `address` as written
    // (DebugTarget::qualifierRefused); "" where it can or does not fit.
    std::string refusedAt(const calcu::machine::DebugTarget& target, std::uint64_t address) const;
    bool operator==(const Qualifier&) const = default;
};

} // namespace calcu::debugger
