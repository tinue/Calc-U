#include "AppPart1403.hpp"

#include <utility>

#include "ShellProduct1403.hpp"
#include "files/Files.hpp"

namespace c1403 {

namespace sessions = calcu::sessions;

AppPart1403::AppPart1403(AppSetup1403 setup)
    : setup_(std::move(setup)),
      bundle_(setup_.examplesFolder.empty()
                  ? nullptr
                  : std::make_unique<calcu::presets::DirectoryPresetBundle>(calcu::files::toPath(setup_.examplesFolder))),
      lib_(librarySetup()) {}

AppPart1403::~AppPart1403() = default;

calcu::parts::LibraryPartsSetup AppPart1403::librarySetup() {
    data_.font = c1403::displayFont(setup_.roms.set.get());
    calcu::parts::LibraryPartsSetup s = c1403::librarySetup(data_, *setup_.settings, *setup_.paths, setup_.roms, setup_.hostFolders,
                                                            setup_.mediaFolder, setup_.cardsFolder);
    s.hosting = setup_.hosting;
    // A GUI draws the models with a faceplate.
    s.hostDraws = [](const calcu::machine::ModelId& m) { return faceplateLayout(m) != nullptr; };
    s.bundle = bundle_.get();
    s.uploadFolder = setup_.uploadFolder;
    s.cacheFolder = setup_.cacheFolder;
    return s;
}

std::vector<sessions::SessionPart*> AppPart1403::sessionParts(std::vector<sessions::SessionPart*> host,
                                                             std::vector<sessions::SessionPart*> after) {
    calcu::parts::SessionSlots slots;
    slots.host = std::move(host);
    slots.product = {&data_.driveLog};
    slots.after = std::move(after);
    return lib_.sessionParts(slots);
}

sessions::ProductSession<AppPart1403> make1403Session(AppSetup1403 setup, calcu::shell::HostSessionSetup host) {
    setup.hosting = host.hosting;   // the session's and the parts' are one
    auto part = std::make_shared<AppPart1403>(std::move(setup));
    AppPart1403& p = *part;
    host.owned = std::move(part);
    return calcu::shell::makeHostSession(p, std::move(host));
}

} // namespace c1403
