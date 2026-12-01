#pragma once
#include <string>

// The library's bundled disks where the source tree has them
// (library/media/floppies): for the harness and the tests, which run on the
// source tree. An app or a Web page finds them in its own bundle
// (media::bundledFloppies). The folder comes from calcu_library's build
// (CALCU_LIBRARY_FLOPPIES_DIR), so no run depends on its working folder.

namespace calcu::media {

inline std::string sourceTreeFloppies() { return CALCU_LIBRARY_FLOPPIES_DIR; }

} // namespace calcu::media
