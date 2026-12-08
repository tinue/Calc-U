#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "debugger/Listing.hpp"

// ── ROM sources ──────────────────────────────────────────────────────────
//
// The annotated disassemblies of the ROMs: Calc-U-SDK's
// `machines/*/disasm/` (what the DAP configuration's `romSources` names;
// the published *-ROM repositories' `disasm/` are no longer written), made
// in the ROM-Dev repositories. Each `X.asm` is cuasm source that assembles
// to its dump, and `X.dbg.json` beside it is cuasm's debug info for it
// (debugger/CuasmListing). The first lines of the `.asm` name the dump it
// was made from with its MD5, so the debugger finds the file of a ROM image
// the machine runs by the image's MD5.
//
// The listing comes from the `.dbg.json` where it is usable: format and
// version known, its first source this `.asm` with the MD5 of its text
// (not edited since), one output whose MD5 and size are the image's (the
// lines' bytes are the image's; its plain file `X.bin` is not written).
// It maps every line, data lines too, and its labels are the symbols
// (constants are left out, as equates are below).
//
// Else (no image given, no `.dbg.json`, or a stale one) the comments do,
// in a cuasm source as `cuasm disasm` and the ROM-Dev generators write it
// (a ROM source of your own may have no `.dbg.json`): every code line
// ends with `; AAAA  hexbytes  comment`, its address and the bytes it
// assembles to, after its labels (`NAME:`, a local `.name:` under the
// global label before it). Constants (`NAME = value`) and data lines
// (`.db`, `.dw`, `.ds`, …) take no part there: their comment shows the
// bytes as text or not at all, and code never stands there.

namespace calcu::debugger {

/// The MD5 the first lines of `text` name (`MD5 <32 hex digits>`), lower
/// case; "" if none.
std::string romSourceMd5(const std::vector<std::string>& text);
/// The same from the first lines of the file at `path`; "" if it names
/// none or cannot be read.
std::string romSourceMd5Of(const std::string& path);

/// The bytes of the ROM image a source is matched to (by its MD5).
struct RomImage {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0;
};

/// The `.dbg.json` beside the ROM source at `path` (`X.asm`: `X.dbg.json`).
std::string romSourceDebugInfoPath(const std::string& path);

/// A ROM source's listing from its `.dbg.json` (`path` is the `.asm`), its
/// lines' bytes from `image`. False with `why` when the file is not
/// usable (see above).
bool readRomSourceDebugInfo(const std::string& path, const RomImage& image, Listing* out, std::string* why,
                            SourceReader reader = diskReader());

/// The lines of a ROM source and its labels as symbols: from its
/// `.dbg.json` when `image` is given and the file is usable, else from its
/// comments (the code lines; `path` is the listing's one file). A
/// `.dbg.json` that is there but not usable is no error: `note` says why
/// the comments were read instead. False with `error` when the file cannot
/// be read or has no code line.
bool readRomSource(const std::string& path, Listing* out, std::string* error, const RomImage& image = {},
                   std::string* note = nullptr, SourceReader reader = diskReader());
/// The same from its text.
void parseRomSource(const std::string& path, const std::vector<std::string>& text, Listing* out);

/// Every `.asm` file under the folders, recursively, sorted. A folder that
/// is not one, or cannot be read, goes to `problems`.
std::vector<std::string> findRomSources(const std::vector<std::string>& folders, std::vector<std::string>* problems);

} // namespace calcu::debugger
