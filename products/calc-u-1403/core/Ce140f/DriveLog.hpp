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

    struct Line {
        std::string text;
        bool ioFailed = false;   // a failure of the computer's files (for the app log too)
    };
    // The lines since the last call.
    virtual std::vector<Line> take() = 0;
};

} // namespace c1403
