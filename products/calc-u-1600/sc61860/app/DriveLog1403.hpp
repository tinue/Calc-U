#pragma once
#include "sessions/SessionPart.hpp"

// The host drive's lines (Ce140f/DriveLog: an error and its meaning, a
// refused INIT) into the session's log (shown in the INSPECTOR); a failure of the
// computer's files also into the app log, at warn.

namespace c1403 {

class DriveLogPart1403 final : public calcu::sessions::SessionPart {
public:
    void attach(calcu::sessions::SessionSetup&) override {}
    void afterCall(calcu::sessions::SessionContext&, calcu::pacing::WallTime) override;
};

} // namespace c1403
