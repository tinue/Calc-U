#pragma once
#include <string>
#include <vector>

#include "machine/Catalogue.hpp"
#include "media/Floppy.hpp"
#include "media/Kind.hpp"

// Calc-U-1600's kinds of medium: the battery-backed module (`.module.yaml`, version 1, held by
// a module slot), the floppy disk (the library's, media/Floppy: the
// CE-1600F's place `floppy`, sides 0 and 1) and the cassette (`.cassette.yaml`,
// version 1, with its WAV, in the cassette folder; the place word `cassette`).
// Their codecs read and write the files (docs/formats/media.md §2, §3,
// help/10-module-definition-format.md); the content they give is
// core/Machine/SharpMediaPlaces.hpp's ModuleContent and TapeContent and
// the library's FloppyContent, which the library hands through unread.

namespace cu1600 {

inline constexpr const char* kModuleKind = "battery-backed-module";
inline constexpr const char* kFloppyKind = calcu::media::kFloppyKind;
inline constexpr const char* kCassetteKind = "cassette";
inline constexpr const char* kCassetteFileSuffix = ".cassette.yaml";

// The three kinds. `bundledDir` holds the bundled templates (the module
// definitions, the `empty` cassette), `floppiesDir` the `blank` and
// `formatted` disks (the library's media/floppies/, beside the modules
// once installed);
// `catalogue` gets the descriptor of a saved module the first time one is
// plugged in (a module request names a peripheral of the catalogue).
std::vector<calcu::media::KindDecl> mediaKinds(const std::string& bundledDir, calcu::machine::Catalogue& catalogue,
                                               const std::string& floppiesDir);

// The modules that are not media in a slot's picker: the module's
// name, its description as the tooltip, in the catalogue's order.
calcu::media::ModuleListing moduleListing();

} // namespace cu1600
