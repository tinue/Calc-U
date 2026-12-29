#pragma once
#include <string>
#include <utility>

#include "app/Settings.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "settings/HostDirs.hpp"
#include "settings/Paths.hpp"

// ── AppPaths: where the app's files live ─────────────────────────────────
//
// The bundled folders and how a path is shown to the user. The places the
// app writes to come from the library (places(), calcu::settings::Paths):
// the frontend passes the host's folders (calcu::settings::HostDirs: home,
// settings base, and on the Web the save folder) and the bundled folders
// (BundleDirs: *.module.yaml / *.floppy.yaml templates and ROM images, read
// only).
namespace cu1600 {

// The bundled folders the frontend passes.
struct BundleDirs {
    BundleDirs(std::string resources = {}, std::string examples = {})
        : bundledResources(std::move(resources)), bundledExamples(std::move(examples)) {}
    std::string bundledResources;
    // The bundled example presets (examples/bundle.yaml and its folders);
    // empty = "<bundledResources>/examples".
    std::string bundledExamples;
    // Where the ROM set, the module definitions (and the media templates
    // beside them) and the host drive's ROM lie when they are not all in
    // bundledResources, as in the source tree the harness reads
    // (roms/, frontends/qt6/resources/cards/, firmware/pc1600-hostdrive/);
    // empty = bundledResources.
    std::string roms, modules, hostDriveRom;
    // The library's bundled disks and tapes: empty = floppies/ and
    // cassettes/ in bundledResources (media::bundledFloppies,
    // media::bundledCassettes); the harness names the source tree's.
    std::string floppies, cassettes;
    // The bundled devices (devices/, app/devices/DeviceLibrary): empty =
    // devices/ in bundledResources (a Mac app: Contents/PlugIns/devices); and a folder of devices of this run only
    // (the harness's --devices).
    std::string devices, moreDevices;
};

// A bundled preset as Settings stores it: "examples:pc1600/basic/hanoi.pc1600",
// relative to AppPaths::bundledExamplesDir(), so it survives the app moving.
constexpr const char* kExamplePresetPrefix = "examples:";

class AppPaths {
public:
    AppPaths(const Settings& settings, calcu::settings::HostDirs host, BundleDirs bundle)
        : m_paths(settings.file(), std::move(host)), m_bundle(std::move(bundle)) {}

    const std::string& bundledResourcesDir() const { return m_bundle.bundledResources; }
    const std::string& bundledRomsDir() const { return orResources(m_bundle.roms); }
    const std::string& bundledModulesDir() const { return orResources(m_bundle.modules); }
    const std::string& bundledHostDriveRomDir() const { return orResources(m_bundle.hostDriveRom); }
    std::string bundledFloppiesDir() const {
        return m_bundle.floppies.empty() ? calcu::media::bundledFloppies(m_bundle.bundledResources) : m_bundle.floppies;
    }
    std::string bundledCassettesDir() const {
        return m_bundle.cassettes.empty() ? calcu::media::bundledCassettes(m_bundle.bundledResources) : m_bundle.cassettes;
    }
    std::string bundledDevicesDir() const {
        const std::string& data = m_bundle.bundledResources;
        if (!m_bundle.devices.empty() || data.empty()) return m_bundle.devices;
        // In a Mac app, code lies in PlugIns, where it is signed with the app.
        constexpr std::string_view kMac = "/Contents/Resources";
        if (data.size() > kMac.size() && data.compare(data.size() - kMac.size(), kMac.size(), kMac) == 0)
            return data.substr(0, data.size() - std::string_view("Resources").size()) + "PlugIns/devices";
        return data + "/devices";
    }
    const std::string& moreDevicesDir() const { return m_bundle.moreDevices; }
    const std::string& homeDir() const { return m_paths.hostDirs().home; }
    std::string bundledExamplesDir() const;
    // The library's places (settings file, save folder, ...).
    const calcu::settings::Paths& places() const { return m_paths; }

    // A preset reference -- a path, or an "examples:" one -- as a path.
    std::string resolvePresetRef(const std::string& ref) const;

    // `path` the way every label shows one: under the home folder as
    // "~/...", else as is. A screenshot run's throwaway home thus reads
    // like a fresh install's.
    std::string displayPath(const std::string& path) const;

private:
    const std::string& orResources(const std::string& dir) const { return dir.empty() ? m_bundle.bundledResources : dir; }
    calcu::settings::Paths m_paths;
    BundleDirs m_bundle;
};


// "a/b" joined the way every path here is built (forward slashes; an
// absolute `name` wins).
std::string joinPath(const std::string& dir, const std::string& name);

// The folder of the host drive for `folder`'s models: the fixed one, else the
// one last chosen, else "Host drive" in the Calc-U folder, never the whole
// home folder, since a device gets it unasked. Creates nothing.
std::string hostDriveStartFolder(const Settings& settings, const AppPaths& paths, OpenFolder folder);

// True if `path` resolves to somewhere inside `dir` (both canonicalized;
// false if either doesn't exist). Whole path components only:
// "<dir>-backup/x" is not under "<dir>".
bool isUnderDir(const std::string& path, const std::string& dir);


} // namespace cu1600
