#pragma once
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

// A folder on the host as the drive of a machine with 8.3 file names (the
// host drives of Calc-U-1600 and Calc-U-1403). The machine's own drive code
// (its function calls, its frames, its errors) stays in the product; this is
// what every such drive does with the host's files:
//
// - Visible: regular files (or, when asked, folders) whose name fits 8.3
//   with characters the machine's name parser accepts, after upper-casing.
//   Long names, a second dot and dotfiles are not shown and never touched.
// - Case: names are matched upper-cased. When two host names fold to the
//   same 8.3 name, the exact upper-case spelling wins, else the first by
//   host name; the other stays hidden. A file keeps its host spelling.
// - Folders that are symlinks are left out, so nothing leads out of the
//   folder.
// - Protected (the machine's P) is the owner's write permission taken
//   away; hidden is the macOS hidden flag (elsewhere never set).

namespace calcu::files {

// Whether the machine's name parser accepts the (upper-cased) character.
using NameCharRule = bool (*)(char);

inline constexpr std::size_t kShortNameSize = 11;   // "NAME    EXT"

// The 11-character form ("NAME    EXT", space-padded) of a host file name,
// or "" when the machine cannot name the file.
std::string shortName(const std::string& hostName, NameCharRule ok);

// The host file name ("NAME.EXT") of an 11-character name without wildcards.
std::string hostNameOf(const std::string& shortName);

// Whether `name` matches `pattern` (both 11 characters; '?' in the
// pattern matches any character).
bool shortNameMatches(const std::string& pattern, const std::string& name);

struct HostFolderEntry {
    std::string shortName;            // 11 characters, upper case
    std::filesystem::path path;
    bool isProtected = false;         // no owner write permission
    bool hidden = false;              // the macOS hidden flag
    std::uint64_t size = 0;
    std::time_t mtime = 0;
};

// Every file (with `directories`: every folder) of `dir` the machine can
// see, sorted by short name; with `pattern` only those that match it.
std::vector<HostFolderEntry> hostFolderListing(const std::filesystem::path& dir, NameCharRule ok,
                                               bool directories = false, const std::string* pattern = nullptr);

// Attributes, size and time of one host file (or folder) into `e`.
void statInto(HostFolderEntry& e, bool directory = false);

// Protected: the owner's write permission removed (true) or given (false).
void setProtected(const std::filesystem::path&, bool on, std::error_code&);
// The macOS hidden flag; elsewhere nothing happens. False when it failed.
bool setHidden(const std::filesystem::path&, bool on);

// The bytes free for the user on the volume of `dir` (0 when unknown).
std::uint64_t freeBytes(const std::filesystem::path& dir);

// Writes `bytes` as the whole file `p`: into a temporary file next to it,
// then renamed into place, so the file is never left half written. False
// with the system's reason in `problem`.
bool writeWholeFile(const std::filesystem::path& p, const std::vector<std::uint8_t>& bytes, std::string* problem);

} // namespace calcu::files
