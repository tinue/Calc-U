#include "Ce140f/HostFolderVolume.hpp"

#include <cstring>
#include <system_error>

#include "files/Files.hpp"
#include "files/HostFolder.hpp"
#include "settings/AtomicFile.hpp"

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

std::vector<VolumeEntry> HostFolderVolume::list(const std::string& pattern, VolumeError&) {
    std::vector<VolumeEntry> out;
    if (!usable()) return out;
    for (const HostFolderEntry& e : calcu::files::hostFolderListing(folder_, nameChar, false, &pattern))
        out.push_back(VolumeEntry{e.shortName, e.isProtected, e.size});
    return out;
}

std::optional<HostFolderEntry> HostFolderVolume::entry(const std::string& name) const {
    auto found = calcu::files::hostFolderListing(folder_, nameChar, false, &name);
    if (found.empty()) return std::nullopt;
    return std::move(found.front());
}

fs::path HostFolderVolume::newPath(const std::string& name) const {
    return folder_ / calcu::files::toPath(calcu::files::hostNameOf(name));
}

namespace {

// A name the folder can take: no wildcard, no leading space, every other
// character one a host name can hold.
bool badName(const std::string& name) {
    if (name.find('?') != std::string::npos || name.empty() || name[0] == ' ') return true;
    for (char c : name)
        if (c != ' ' && !HostFolderVolume::nameChar(c)) return true;
    return false;
}

} // namespace

std::optional<std::vector<std::uint8_t>> HostFolderVolume::read(const std::string& name, VolumeError& why) {
    if (!usable()) {
        why = VolumeError::Io;
        return std::nullopt;
    }
    const auto e = entry(name);
    if (!e) {
        why = VolumeError::NotFound;
        return std::nullopt;
    }
    auto bytes = calcu::files::readBytes(e->path, nullptr);
    if (!bytes) why = VolumeError::Io;
    return bytes;
}

VolumeError HostFolderVolume::write(const std::string& name, const std::vector<std::uint8_t>& bytes) {
    if (!usable()) return VolumeError::Io;
    if (badName(name)) return VolumeError::BadName;
    const auto e = entry(name);
    if (e && e->isProtected) return VolumeError::Protected;
    // A file written again keeps its host spelling.
    const fs::path target = e ? e->path : newPath(name);
    const auto w = calcu::settings::writeFileAtomically(calcu::files::fromPath(target),
                                                        std::string(bytes.begin(), bytes.end()));
    return w.ok ? VolumeError::None : VolumeError::DiskFull;
}

VolumeError HostFolderVolume::remove(const std::string& name) {
    const auto e = entry(name);
    if (!e) return VolumeError::NotFound;
    if (e->isProtected) return VolumeError::Protected;
    std::error_code ec;
    fs::remove(e->path, ec);
    return ec ? VolumeError::Io : VolumeError::None;
}

VolumeError HostFolderVolume::rename(const std::string& from, const std::string& to) {
    const auto e = entry(from);
    if (!e) return VolumeError::NotFound;
    if (e->isProtected) return VolumeError::Protected;
    if (badName(to)) return VolumeError::BadName;
    if (entry(to)) return VolumeError::Exists;
    std::error_code ec;
    fs::rename(e->path, newPath(to), ec);
    return ec ? VolumeError::Io : VolumeError::None;
}

VolumeError HostFolderVolume::setProtected(const std::string& name, bool on) {
    const auto e = entry(name);
    if (!e) return VolumeError::NotFound;
    std::error_code ec;
    calcu::files::setProtected(e->path, on, ec);
    return ec ? VolumeError::Io : VolumeError::None;
}

std::uint64_t HostFolderVolume::freeBytes() { return usable() ? calcu::files::freeBytes(folder_) : 0; }

std::string HostFolderVolume::where() const { return calcu::files::fromPathNative(folder_); }

} // namespace c1403
