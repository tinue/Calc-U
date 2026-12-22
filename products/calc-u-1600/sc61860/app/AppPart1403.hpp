#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Product1403.hpp"
#include "parts/LibraryParts.hpp"
#include "presets/Source.hpp"
#include "roms/Lookup.hpp"
#include "sessions/AppSession.hpp"
#include "sessions/SessionPart.hpp"
#include "settings/Paths.hpp"
#include "settings/SettingsFile.hpp"
#include "shell/HostSession.hpp"

// ── AppPart1403: Calc-U-1403's app layer in a GUI's app session ─────────
//
// The library's app session holds the machine session, the pacer, the
// operations, busy and the messages. This part owns the library's parts
// (parts::LibraryParts) on Calc-U-1403's data (librarySetup in
// app/Product1403, the harness's too; the program loading among them, over
// app/Loader1403) and adds what a GUI has: paced
// hosting, the models it draws (those with a faceplate: the PC-1403H and
// the PC-1403), the bundle of examples/, Load Preset…'s presets, the Web's upload
// folder and file cache. The product's own part is the host drive's log
// (app/DriveLog1403); it has no control rules: the control state is the
// library's (with the host drive's entries, media/HostDrive).
//
// The host builds it, hands sessionParts() to its session (make1403Session
// does both) and sends `start`. Single-threaded: on the session's thread.

namespace c1403 {

struct AppSetup1403 {
    // The host's ROM lookup (lookUpRoms of its bundle): a model whose files
    // are all good runs (RomPolicy::PerModel).
    calcu::roms::LookupResult roms;
    // The product's settings and the host's places on them; both outlive
    // the part.
    calcu::settings::SettingsFile* settings = nullptr;
    const calcu::settings::Paths* paths = nullptr;
    // The bundled examples (examples/ as bundle.yaml lists them); empty:
    // none (a bundle path is refused).
    std::string examplesFolder;
    // The Web: where several files of the preset picker's upload become one
    // folder, and the file cache; unset: none.
    std::optional<std::string> uploadFolder;
    std::optional<std::string> cacheFolder;
    calcu::sessions::Hosting hosting = calcu::sessions::Hosting::Paced;
    // The host hands over a folder (Qt: the host drive); the Web does not.
    bool hostFolders = false;
    // Where the library's bundled media lie: floppies/ (the CE-140F's
    // Blank and Formatted), cassettes/ (the CE-126P's Blank).
    std::string mediaFolder;
    // The bundled RAM cards of the PC-1360 (`.ramcard.yaml`).
    std::string cardsFolder;
};

class AppPart1403 final {
public:
    explicit AppPart1403(AppSetup1403 setup);
    ~AppPart1403();
    AppPart1403(const AppPart1403&) = delete;
    AppPart1403& operator=(const AppPart1403&) = delete;

    // Every part of the session in the one order (parts::LibraryParts): the
    // control part, the host's `host`, the library's, then the host's
    // `after`.
    std::vector<calcu::sessions::SessionPart*> sessionParts(std::vector<calcu::sessions::SessionPart*> host = {},
                                                            std::vector<calcu::sessions::SessionPart*> after = {});
    calcu::parts::LibraryParts& libraryParts() { return lib_; }
    const calcu::roms::LookupResult& romLookup() const { return setup_.roms; }
    // The display's glyphs of the ROM set (the preset rules' `expect:`).
    const DisplayFont1403& displayFont() const { return data_.font; }

private:
    calcu::parts::LibraryPartsSetup librarySetup();

    AppSetup1403 setup_;
    ProductData1403 data_;
    std::unique_ptr<calcu::presets::DirectoryPresetBundle> bundle_;   // null without an examples folder
    calcu::parts::LibraryParts lib_;
};

// Calc-U-1403's app session for a host (Qt6, the tests; the Web engine
// with its own parts in `host.before`/`after`): the part, owned by the
// session through `host.owned`, on the library's builder
// (calcu::shell::makeHostSession).
calcu::sessions::ProductSession<AppPart1403> make1403Session(AppSetup1403 setup, calcu::shell::HostSessionSetup host);

} // namespace c1403
