#include "DriveLog1403.hpp"

#include "Ce140f/DriveLog.hpp"

namespace c1403 {

void DriveLogPart1403::afterCall(calcu::sessions::SessionContext& s, calcu::pacing::WallTime) {
    calcu::machine::Machine* m = s.machine();
    DriveLog* log = m ? calcu::machine::first<DriveLog>(*m) : nullptr;
    if (!log) return;
    bool ioFailed = false;
    for (const std::string& line : log->take(ioFailed)) {
        s.log(line);
        if (ioFailed) s.appLog().warn(line);
    }
}

} // namespace c1403
