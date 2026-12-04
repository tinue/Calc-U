#pragma once
#include <filesystem>
#include <string>
#include <system_error>

#include "media/Cassette.hpp"
#include "media/Floppy.hpp"

// The library's bundled media where the source tree has them
// (library/media/floppies, library/media/cassettes): for the harness and the
// tests, which run on the source tree. An app or a Web page finds them in its
// own bundle (media::bundledFloppies, media::bundledCassettes). The folders
// come from calcu_library's build (CALCU_LIBRARY_MEDIA_DIR), so no run
// depends on its working folder.

namespace calcu::media {

inline std::string sourceTreeMedia() { return CALCU_LIBRARY_MEDIA_DIR; }
inline std::string sourceTreeFloppies() { return std::string(CALCU_LIBRARY_MEDIA_DIR) + "/" + kBundledFloppiesFolder; }
inline std::string sourceTreeCassettes() { return std::string(CALCU_LIBRARY_MEDIA_DIR) + "/" + kBundledCassettesFolder; }

// The disks and tapes into `bundle`'s floppies/ and cassettes/, as an app or
// a page bundles them (for a test's bundle); false when one could not be
// copied.
inline bool copySourceTreeMedia(const std::filesystem::path& bundle) {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const char* folder : {kBundledFloppiesFolder, kBundledCassettesFolder}) {
        const fs::path to = bundle / folder;
        fs::create_directories(to, ec);
        for (const auto& f : fs::directory_iterator(fs::path(CALCU_LIBRARY_MEDIA_DIR) / folder, ec))
            if (f.is_regular_file() && !fs::copy_file(f.path(), to / f.path().filename(), ec)) return false;
        if (ec) return false;
    }
    return true;
}

} // namespace calcu::media
