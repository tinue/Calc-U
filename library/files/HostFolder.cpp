#include "files/HostFolder.hpp"

#include <sys/stat.h>
#include <sys/types.h>
#if defined(__APPLE__)
#include <unistd.h>   // chflags
#endif

#include <algorithm>
#include <cctype>
#include <map>
#include <tuple>

#include "files/Files.hpp"

namespace calcu::files {

namespace fs = std::filesystem;

namespace {

char upper(char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }

// A file with another name has no short name. Its name is never converted to
// text: on Windows that can throw.
bool ascii(const fs::path& name) {
    return std::all_of(name.native().begin(), name.native().end(), [](auto c) { return c > 0 && c < 0x7F; });
}

} // namespace

std::string shortName(const std::string& hostName, NameCharRule ok) {
    const std::size_t dot = hostName.find('.');
    const std::string base = hostName.substr(0, dot);
    const std::string ext = dot == std::string::npos ? "" : hostName.substr(dot + 1);
    if (base.empty() || base.size() > 8 || ext.size() > 3) return {};
    if (ext.find('.') != std::string::npos) return {};
    std::string out(kShortNameSize, ' ');
    for (std::size_t i = 0; i < base.size(); ++i) {
        const char c = upper(base[i]);
        if (!ok(c)) return {};
        out[i] = c;
    }
    for (std::size_t i = 0; i < ext.size(); ++i) {
        const char c = upper(ext[i]);
        if (!ok(c)) return {};
        out[8 + i] = c;
    }
    return out;
}

std::string hostNameOf(const std::string& name) {
    std::string base = name.substr(0, 8), ext = name.substr(8, 3);
    base.erase(base.find_last_not_of(' ') + 1);
    ext.erase(ext.find_last_not_of(' ') + 1);
    return ext.empty() ? base : base + "." + ext;
}

bool shortNameMatches(const std::string& pattern, const std::string& name) {
    if (pattern.size() < kShortNameSize || name.size() < kShortNameSize) return false;
    for (std::size_t i = 0; i < kShortNameSize; ++i)
        if (pattern[i] != '?' && pattern[i] != name[i]) return false;
    return true;
}

void statInto(HostFolderEntry& e, bool directory) {
#ifdef _WIN32
    struct _stat64 st{};
    const bool ok = ::_wstat64(e.path.c_str(), &st) == 0;
#else
    struct stat st{};
    const bool ok = ::stat(e.path.c_str(), &st) == 0;
#endif
    e.mtime = ok ? st.st_mtime : std::time(nullptr);
    e.isProtected = false;
    e.hidden = false;
    e.size = 0;
    if (directory || !ok) return;
#if defined(S_IWUSR)
    e.isProtected = !(st.st_mode & S_IWUSR);
#else
    e.isProtected = !(st.st_mode & _S_IWRITE);
#endif
#if defined(__APPLE__)
    e.hidden = (st.st_flags & UF_HIDDEN) != 0;
#endif
    e.size = static_cast<std::uint64_t>(st.st_size);
}

std::vector<HostFolderEntry> hostFolderListing(const fs::path& dir, NameCharRule ok, bool directories,
                                               const std::string* pattern) {
    struct Candidate {
        bool inexact;       // not the exact upper-case spelling of its short name
        std::string host;   // host file name
        std::string name;   // short name
        fs::path path;
    };
    std::vector<Candidate> files;
    std::error_code ec;
    for (auto it = fs::directory_iterator(dir, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        std::error_code fec;
        const bool wanted = directories ? it->is_directory(fec) && !it->is_symlink(fec) : it->is_regular_file(fec);
        if (!wanted) continue;
        const fs::path file = it->path().filename();
        if (!ascii(file)) continue;
        std::string host = fromPath(file);
        std::string name = shortName(host, ok);
        if (name.empty()) continue;
        const bool inexact = host != hostNameOf(name);
        files.push_back({inexact, std::move(host), std::move(name), it->path()});
    }
    // Exact upper-case spellings first, then by host name: the first file
    // claiming a short name keeps it.
    std::sort(files.begin(), files.end(), [](const Candidate& a, const Candidate& b) {
        return std::tie(a.inexact, a.host) < std::tie(b.inexact, b.host);
    });
    std::map<std::string, HostFolderEntry> byName;
    for (auto& c : files) {
        // Only the entries asked for get stat'ed (a pattern matches on the
        // short name, so every host file claiming that name matches alike).
        if (byName.count(c.name) || (pattern && !shortNameMatches(*pattern, c.name))) continue;
        HostFolderEntry e;
        e.shortName = c.name;
        e.path = std::move(c.path);
        statInto(e, directories);
        byName.emplace(c.name, std::move(e));
    }
    std::vector<HostFolderEntry> out;
    out.reserve(byName.size());
    for (auto& [name, e] : byName) out.push_back(std::move(e));
    return out;
}

void setProtected(const fs::path& p, bool on, std::error_code& ec) {
    fs::permissions(p, fs::perms::owner_write, on ? fs::perm_options::remove : fs::perm_options::add, ec);
}

bool setHidden(const fs::path& p, bool on) {
#if defined(__APPLE__)
    struct stat st{};
    if (::stat(p.c_str(), &st) != 0) return false;
    const auto flags = on ? (st.st_flags | UF_HIDDEN) : (st.st_flags & ~UF_HIDDEN);
    return flags == st.st_flags || ::chflags(p.c_str(), flags) == 0;
#else
    (void)p;
    (void)on;
    return true;
#endif
}

std::uint64_t freeBytes(const fs::path& dir) {
    std::error_code ec;
    const auto space = fs::space(dir, ec);
    return ec ? 0 : static_cast<std::uint64_t>(space.available);
}

} // namespace calcu::files
