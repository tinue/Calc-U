#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Connector/DeviceCard.hpp"
#include "machine/Catalogue.hpp"

// ── DeviceLibrary: the compiled devices ─────────────────────────────────
//
// Loads a device (docs/formats/device.md) from its shared library and adds it
// to the catalogue as a peripheral: the devices of a folder at the start, one
// named by a preset or the harness when it is asked for. A library stays
// loaded to the end of the process, so a device compiled again is seen after
// the next start. Under Emscripten nothing can be loaded, and each call says so.

namespace cu1600 {

enum class HostSystem { MacOS, Linux, Windows };
HostSystem thisSystem();

inline constexpr std::string_view kDevicePart = ".device";
// ".device.dylib", ".device.so", ".device.dll".
std::string deviceSuffix(HostSystem);
// A name that means a device: with a suffix of any system, or with
// ".device" alone.
bool isDeviceFile(std::string_view path);
// The file of this system the name means: a preset written on another system
// works here too.
std::string deviceFileFor(std::string_view path, HostSystem);

class DeviceLibrary {
public:
    // `dataFolder(name)`: the folder for that device's own files, made if it
    // is not there; "" for none.
    DeviceLibrary(calcu::machine::Catalogue& catalogue, std::function<std::string(const std::string& name)> dataFolder);

    // Every device of the folder that is not in the catalogue yet, by file
    // name; a folder that is not there has none. A file that cannot be used
    // is passed over with a log line.
    void addFolder(const std::string& folder);
    // The device of that file, loaded if it is not yet.
    struct Loaded {
        std::optional<calcu::machine::PeripheralId> id;
        std::string problem;   // a sentence, when there is no id
    };
    Loaded add(const std::string& path);
    // A device given as its functions (null: refused), without a library in
    // the tests.
    Loaded addTable(const calcu::device::DeviceTable*, const std::string& file, std::shared_ptr<const void> library = {});

    // What the devices and this wrote since the last call. Kept until asked
    // for, since a device may write while its machine ends with the session.
    using Line = std::pair<calcu::device::LogLevel, std::string>;
    std::vector<Line> takeLog();

private:
    calcu::machine::Catalogue& m_catalogue;
    std::function<std::string(const std::string&)> m_dataFolder;
    std::map<std::string, calcu::machine::PeripheralId> m_byFile;
    std::shared_ptr<std::vector<Line>> m_log = std::make_shared<std::vector<Line>>();
};

} // namespace cu1600
