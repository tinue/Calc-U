// `host-drive <folder>|off`: the host drive (media/HostDrive) with a folder
// on this computer, or unplugged. Only for a product with a host drive.
#include "files/Files.hpp"
#include "harness/Commands.hpp"
#include "harness/HarnessHost.hpp"
#include "media/HostDrive.hpp"

#include <filesystem>
#include <system_error>

namespace calcu::harness {

void addHostDriveCommand(CommandRegistry& r) {
    r.add("host-drive", [](CommandContext& c) -> Reply {
        const std::string arg = c.line.argText;
        if (arg.empty()) return refusedReply("usage: host-drive <folder> | off");
        std::string dir;
        if (arg != "off") {
            namespace fs = std::filesystem;
            std::error_code ec;
            const fs::path p = files::toPath(arg);
            if (!fs::is_directory(p, ec)) return refusedReply("The path " + arg + " is no folder.");
            dir = files::fromPathNative(fs::absolute(p, ec));
        }
        return fromSessionReply(c.host.command(
            sessions::Command{media::kMountHostDriveCommand, sessions::Value::object({{"dir", dir}})}));
    }, "host-drive <folder> | off  a folder on this computer as the host drive, or none");
}

} // namespace calcu::harness
