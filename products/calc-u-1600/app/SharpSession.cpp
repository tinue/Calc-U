#include "app/SharpSession.hpp"

#include <memory>

namespace cu1600 {

namespace sessions = calcu::sessions;

sessions::ProductSession<SharpAppPart> makeSharpSession(Settings& settings, AppPaths& paths,
                                                        SharpSessionOptions options) {
    SharpAppPartOptions partOptions;
    partOptions.hostFolders = options.hostFolders;
    partOptions.rememberedFolders = options.rememberedFolders;
    auto part = std::make_shared<SharpAppPart>(settings, paths, std::move(partOptions));
    SharpAppPart& p = *part;
    calcu::shell::HostSessionSetup host = std::move(options);
    host.owned = std::move(part);
    return calcu::shell::makeHostSession(p, std::move(host));
}

} // namespace cu1600
