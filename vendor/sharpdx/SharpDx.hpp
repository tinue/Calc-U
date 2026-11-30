#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "sharpdx/sharpdx.h"

// ── libsharpdx's C++ face ──────────────────────────────────────────────
//
// What every product's program loader asks libsharpdx the same way: what a
// file is, a listing tokenized into the lines a machine stores and back,
// the words for a file of any kind, and the two refusals that do not depend
// on the machine. libsharpdx's buffers are freed here, and its errors come
// back as text. Which kinds a machine loads, and its other refusals, stay
// with the product.

namespace sharpdx {

using Bytes = std::vector<std::uint8_t>;

// What a loader wants of a file.
enum class Wanted { Basic, Code };

// The bytes of a buffer libsharpdx handed out, which is freed.
Bytes take(std::uint8_t* out, std::size_t len);

// sde_last_error, or `fallback` when it says nothing.
std::string lastError(std::string_view fallback);

// sde_file_info of `bytes`; nullopt when libsharpdx cannot classify them.
std::optional<SdeFileInfo> fileInfo(const Bytes& bytes);

// A listing tokenized for `device`: the lines as the machine stores them
// (a `#SEGMENT` line as the bare FF of the program area); with `tapeName`
// (PC-1403), a tape image of them under that name.
struct Tokenized {
    bool ok = false;
    Bytes bytes;
    std::string error;   // set when ok == false
};
Tokenized tokenize(SdeDevice device, const Bytes& listing, const std::optional<std::string>& tapeName = std::nullopt);

// Program lines of `device`, with or without its FF markers, as listing
// lines (LF-separated).
struct Lines {
    bool ok = false;
    std::vector<std::string> lines;
    std::string error;   // set when ok == false
};
Lines detokenize(SdeDevice device, const Bytes& records);

// What a file of sde_file_info's kind token holds, in words ("plain text",
// "a PC-1600 file"); the token itself when it has none.
std::string words(std::string_view token);

// The refusals that do not depend on the machine.
inline constexpr const char* kEmptyFile = "The file is empty.";
// "This file holds <words>, not <machine> machine code." (or "… BASIC
// program."); `machine` empty: without the machine's name.
std::string holdsRefusal(std::string_view token, Wanted wanted, std::string_view machine);

}  // namespace sharpdx
