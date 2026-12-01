#include "Ce140f/HostFolderVolume.hpp"

#include <cstring>
#include <system_error>

#include "files/Files.hpp"
#include "files/HostFolder.hpp"

namespace c1403 {

namespace fs = std::filesystem;
using calcu::files::HostFolderEntry;

bool HostFolderVolume::nameChar(char c) {
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return c != '\0' && std::strchr("#$%&'()-@^_`{}", c) != nullptr;
}

bool HostFolderVolume::usable() const {
    std::error_code ec;
    return !folder_.empty() && fs::is_directory(folder_, ec);
}

std::vector<VolumeEntry> HostFolderVolume::list(const std::string& pattern) {
    std::vector<VolumeEntry> out;
    if (!usable()) return out;
    for (const HostFolderEntry& e : calcu::files::hostFolderListing(folder_, nameChar, false, &pattern))
        out.push_back(VolumeEntry{e.shortName, e.isProtected, e.size});
    return out;
}

std::optional<VolumeEntry> HostFolderVolume::find(const std::string& name) {
    const auto found = list(name);
    if (found.empty()) return std::nullopt;
    return found.front();
}

// The file of that name, or the upper-case spelling a new one gets.
fs::path HostFolderVolume::pathOf(const std::string& name) {
    const auto found = calcu::files::hostFolderListing(folder_, nameChar, false, &name);
    if (!found.empty()) return found.front().path;
    return folder_ / calcu::files::toPath(calcu::files::hostNameOf(name));
}

std::optional<std::vector<std::uint8_t>> HostFolderVolume::read(const std::string& name, VolumeError& why) {
    if (!usable()) {
        why = VolumeError::Io;
        return std::nullopt;
    }
    if (!find(name)) {
        why = VolumeError::NotFound;
        return std::nullopt;
    }
    auto bytes = calcu::files::readBytes(pathOf(name), nullptr);
    if (!bytes) why = VolumeError::Io;
    return bytes;
}

VolumeError HostFolderVolume::write(const std::string& name, const std::vector<std::uint8_t>& bytes) {
    if (!usable()) return VolumeError::Io;
    if (name.find('?') != std::string::npos) return VolumeError::BadName;
    for (char c : name)
        if (c != ' ' && !nameChar(c)) return VolumeError::BadName;
    if (name[0] == ' ') return VolumeError::BadName;
    if (const auto e = find(name); e && e->isProtected) return VolumeError::Protected;
    return calcu::files::writeWholeFile(pathOf(name), bytes, nullptr) ? VolumeError::None : VolumeError::DiskFull;
}

VolumeError HostFolderVolume::remove(const std::string& name) {
    const auto e = find(name);
    if (!e) return VolumeError::NotFound;
    if (e->isProtected) return VolumeError::Protected;
    std::error_code ec;
    fs::remove(pathOf(name), ec);
    return ec ? VolumeError::Io : VolumeError::None;
}

VolumeError HostFolderVolume::rename(const std::string& from, const std::string& to) {
    const auto e = find(from);
    if (!e) return VolumeError::NotFound;
    if (e->isProtected) return VolumeError::Protected;
    if (to.find('?') != std::string::npos) return VolumeError::BadName;
    for (char c : to)
        if (c != ' ' && !nameChar(c)) return VolumeError::BadName;
    if (find(to)) return VolumeError::Exists;
    std::error_code ec;
    fs::rename(pathOf(from), folder_ / calcu::files::toPath(calcu::files::hostNameOf(to)), ec);
    return ec ? VolumeError::Io : VolumeError::None;
}

VolumeError HostFolderVolume::setProtected(const std::string& name, bool on) {
    if (!find(name)) return VolumeError::NotFound;
    std::error_code ec;
    calcu::files::setProtected(pathOf(name), on, ec);
    return ec ? VolumeError::Io : VolumeError::None;
}

std::uint64_t HostFolderVolume::freeBytes() { return usable() ? calcu::files::freeBytes(folder_) : 0; }

std::string HostFolderVolume::where() const { return calcu::files::fromPathNative(folder_); }

} // namespace c1403
