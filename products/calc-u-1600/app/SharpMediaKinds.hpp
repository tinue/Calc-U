#pragma once
#include <string>
#include <vector>

#include "machine/Catalogue.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "media/Kind.hpp"

// Calc-U-1600's kinds of medium: the PC-1360's RAM card (`.ramcard.yaml`,
// sc61860/app/MediaKinds1403), the battery-backed module (`.module.yaml`, version 1, held by
// a module slot), the floppy disk (the library's, media/Floppy: the
// CE-1600F's place `floppy` and the CE-140F's two, sides 0 and 1) and the cassette (the library's,
// media/Cassette: `.cassette.yaml` with its WAV, the place word `cassette`).
// The module's codec reads and writes its files
// (help/10-module-definition-format.md); the content it gives is
// core/Machine/SharpMediaPlaces.hpp's ModuleContent, which the library hands
// through unread.

namespace cu1600 {

inline constexpr const char* kModuleKind = "battery-backed-module";
inline constexpr const char* kFloppyKind = calcu::media::kFloppyKind;
inline constexpr const char* kCassetteKind = calcu::media::kCassetteKind;

// The four kinds. `bundledDir` holds the bundled module definitions and RAM cards,
// `floppiesDir` the `blank` and `formatted` disks and `cassettesDir` the
// `blank` tape (the library's media/floppies/ and media/cassettes/, beside
// the modules once installed);
// `catalogue` gets the descriptor of a saved module the first time one is
// plugged in (a module request names a peripheral of the catalogue).
std::vector<calcu::media::KindDecl> mediaKinds(const std::string& bundledDir, calcu::machine::Catalogue& catalogue,
                                               const std::string& floppiesDir, const std::string& cassettesDir);

// The modules that are not media in a slot's picker: the module's
// name, its description as the tooltip, in the catalogue's order.
calcu::media::ModuleListing moduleListing();

} // namespace cu1600
