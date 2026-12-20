#pragma once
#include <filesystem>
#include <string>

#include "Port11/WholeFileVolume.hpp"
#include "files/HostFolder.hpp"

// A folder on the computer as the CE-140F's disk (the host drive): the
// library's host-folder rules (files/HostFolder: 8.3 names, case, P = no
// owner write permission), with the characters the PC-1403's name parser
// takes (FNAME_CHAR 7F79) that a host file name can hold: digits, letters,
// # $ % & ' ( ) - @ ^ _ ` { }. Names with katakana, a space inside or a
// wildcard are not shown. A new file gets the upper-case name; a file that
// is written again keeps its host spelling. INIT is refused: the folder is
// never emptied.

namespace c1403 {

class HostFolderVolume final : public WholeFileVolume {
public:
    explicit HostFolderVolume(std::filesystem::path folder) : folder_(std::move(folder)) {}

    std::vector<VolumeEntry> list(const std::string& pattern, VolumeError& why) override;
    std::optional<std::vector<std::uint8_t>> read(const std::string& name, VolumeError& why) override;
    VolumeError write(const std::string& name, const std::vector<std::uint8_t>& bytes) override;
    VolumeError remove(const std::string& name) override;
    VolumeError rename(const std::string& from, const std::string& to) override;
    VolumeError setProtected(const std::string& name, bool on) override;
    std::uint64_t freeBytes() override;
    VolumeError format() override { return VolumeError::Refused; }
    std::string where() const override;

    const std::filesystem::path& folder() const { return folder_; }
    // Whether a host file name character can stand in a name here.
    static bool nameChar(char c);

private:
    bool usable() const;
    // The host file of that name, in one scan of the folder.
    std::optional<calcu::files::HostFolderEntry> entry(const std::string& name) const;
    // Where a new file of that name goes: its upper-case spelling.
    std::filesystem::path newPath(const std::string& name) const;

    std::filesystem::path folder_;
};

} // namespace c1403
