#include "DriveLog1403.hpp"

#include "Ce140f/DriveLog.hpp"

namespace c1403 {

void DriveLogPart1403::afterCall(calcu::sessions::SessionContext& s, calcu::pacing::WallTime) {
    calcu::machine::Machine* m = s.machine();
    DriveLog* log = m ? calcu::machine::first<DriveLog>(*m) : nullptr;
    if (!log) return;
    for (const DriveLog::Line& line : log->take()) {
        s.log(line.text);
        if (line.ioFailed) s.appLog().warn(line.text);
    }
}

} // namespace c1403
