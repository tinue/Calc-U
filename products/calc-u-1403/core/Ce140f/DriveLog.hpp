#pragma once
#include <string>
#include <vector>

#include "machine/Capability.hpp"

// What the host drive has to tell (an error with its meaning, a refused
// INIT): lines for the session's log, taken by the app layer.

namespace c1403 {

class DriveLog : public calcu::machine::Capability {
public:
    static constexpr calcu::machine::KindId kKind{"c1403.drive-log"};
    calcu::machine::KindId kind() const override { return kKind; }

    // The lines since the last call; `ioFailed`: one of them is a failure of
    // the computer's files (for the app log).
    virtual std::vector<std::string> take(bool& ioFailed) = 0;
};

} // namespace c1403
