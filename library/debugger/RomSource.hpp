#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "debugger/Listing.hpp"

// ── Published ROM sources ────────────────────────────────────────────────
//
// The annotated disassemblies of the ROMs published beside the dumps
// (PC-1403-ROM, PC-1600-ROM, PC-1500-ROM, each `disasm/`). Every code line
// of them ends with a comment `; AAAA  hexbytes  comment`, its address and
// the bytes it assembles to, and every label stands at the start of its
// line (`NAME:`); the first lines name the dump the file was made from with
// its MD5. So such a file maps its lines to addresses without being
// assembled, in any of the assemblers' syntaxes, and the debugger finds the
// file of a ROM image the machine runs by the image's MD5.
//
// Data lines (DB, .dw, defb, …) take no part: their comment shows the bytes
// as text or not at all, and code never stands there.

namespace calcu::debugger {

/// The MD5 the first lines of `text` name (`MD5 <32 hex digits>`), lower
/// case; "" if none.
std::string romSourceMd5(const std::vector<std::string>& text);
/// The same from the first lines of the file at `path`; "" if it names
/// none or cannot be read.
std::string romSourceMd5Of(const std::string& path);

/// The code lines of a ROM source and its labels as symbols; `path` is the
/// listing's one file. False with `error` when the file cannot be read or
/// has no code line.
bool readRomSource(const std::string& path, Listing* out, std::string* error, SourceReader reader = diskReader());
/// The same from its text.
void parseRomSource(const std::string& path, const std::vector<std::string>& text, Listing* out);

/// Every `.asm` file under the folders, recursively, sorted. A folder that
/// is not one, or cannot be read, goes to `problems`.
std::vector<std::string> findRomSources(const std::vector<std::string>& folders, std::vector<std::string>* problems);

} // namespace calcu::debugger
