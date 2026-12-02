#pragma once
#include <filesystem>
#include <string>
#include <system_error>

#include "media/Floppy.hpp"

// The library's bundled disks where the source tree has them
// (library/media/floppies): for the harness and the tests, which run on the
// source tree. An app or a Web page finds them in its own bundle
// (media::bundledFloppies). The folder comes from calcu_library's build
// (CALCU_LIBRARY_FLOPPIES_DIR), so no run depends on its working folder.

namespace calcu::media {

inline std::string sourceTreeFloppies() { return CALCU_LIBRARY_FLOPPIES_DIR; }

// The disks into `bundle`'s floppies/, as an app or a page bundles them
// (for a test's bundle); false when one could not be copied.
inline bool copySourceTreeFloppies(const std::filesystem::path& bundle) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path to = bundle / kBundledFloppiesFolder;
    fs::create_directories(to, ec);
    for (const auto& f : fs::directory_iterator(sourceTreeFloppies(), ec))
        if (f.is_regular_file() && !fs::copy_file(f.path(), to / f.path().filename(), ec)) return false;
    return !ec;
}

} // namespace calcu::media
