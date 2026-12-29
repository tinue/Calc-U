#include "app/devices/DeviceLibrary.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <system_error>

#include "Machine/SharpCatalogue.hpp"
#include "files/Files.hpp"

#if defined(__EMSCRIPTEN__)
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace cu1600 {

namespace dev = calcu::device;
namespace fs = std::filesystem;
using calcu::machine::PeripheralId;

namespace {

bool endsWith(std::string_view s, std::string_view end) {
    return s.size() >= end.size() && s.substr(s.size() - end.size()) == end;
}

// The library's functions, or null with the reason.
struct Opened {
    std::shared_ptr<const void> library;
    const dev::DeviceTable* table = nullptr;
    std::string problem;
};

#if defined(__EMSCRIPTEN__)
Opened openLibrary(const std::string&) { return {nullptr, nullptr, "devices cannot be used in the browser"}; }
#else

Opened openLibrary(const std::string& file) {
    const fs::path path = calcu::files::toPath(file);
    dev::Entry entry = nullptr;
    void* handle = nullptr;
#if defined(_WIN32)
    fs::path native = path;
    const HMODULE h = LoadLibraryExW(native.make_preferred().c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!h) return {nullptr, nullptr, std::system_category().message(static_cast<int>(GetLastError()))};
    handle = h;
    entry = reinterpret_cast<dev::Entry>(reinterpret_cast<void*>(GetProcAddress(h, dev::kEntryName)));
#else
    handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!handle) {
        const char* why = dlerror();
        return {nullptr, nullptr, why ? why : "the system gives no reason"};
    }
    entry = reinterpret_cast<dev::Entry>(dlsym(handle, dev::kEntryName));
#endif
    if (!entry) return {nullptr, nullptr, "it is no Calc-U device (it does not export " + std::string(dev::kEntryName) + ")"};
    // Never closed: a device may have threads or exit handlers of its own.
    return {std::shared_ptr<const void>(handle, [](const void*) {}), entry(), {}};
}
#endif

// The table in this release's size: a device built for an earlier one of the
// same interface version has a shorter table.
std::string takeTable(const dev::DeviceTable* given, dev::DeviceTable& out) {
    if (!given) return "it gives no functions";
    if (given->version != dev::kInterfaceVersion)
        return "it was built for version " + std::to_string(given->version) + " of the device interface, and this Calc-U has version " +
               std::to_string(dev::kInterfaceVersion);
    if (given->size < sizeof(dev::DeviceTable)) return "its table of functions is too short";
    std::memcpy(&out, given, sizeof out);
    if (!out.create || !out.destroy || !out.read || !out.write || !out.snoop || !out.advance || !out.power || !out.folder ||
        !out.save || !out.restore)
        return "a function is missing in its table";
    if (!out.info.name || !out.info.version) return "it has no name or version";
    const std::string_view name = out.info.name;
    // The name is also a preset's value, a menu entry and a folder.
    if (name.empty() || name.front() == '.' || name.front() == ' ' || name.back() == ' ' ||
        name.find_first_of("/\\:*?\"<>|\n\r\t") != std::string_view::npos)
        return "its name \"" + std::string(name) + "\" cannot be used (it is empty, or has one of / \\ : * ? \" < > |)";
    constexpr std::uint32_t kPlugs =
        dev::SlotPC1500 | dev::Slot1PC1600 | dev::Slot2PC1600 | dev::BusPC1500 | dev::BusPC1600;
    if ((out.info.connectors & kPlugs) == 0) return "it fits no connector";
    return {};
}

} // namespace

HostSystem thisSystem() {
#if defined(_WIN32)
    return HostSystem::Windows;
#elif defined(__APPLE__)
    return HostSystem::MacOS;
#else
    return HostSystem::Linux;
#endif
}

std::string deviceSuffix(HostSystem s) {
    const char* kind = s == HostSystem::MacOS ? ".dylib" : s == HostSystem::Windows ? ".dll" : ".so";
    return std::string(kDevicePart) + kind;
}

bool isDeviceFile(std::string_view path) {
    for (const HostSystem s : {HostSystem::MacOS, HostSystem::Linux, HostSystem::Windows})
        if (endsWith(path, deviceSuffix(s))) return true;
    return endsWith(path, kDevicePart);
}

std::string deviceFileFor(std::string_view path, HostSystem system) {
    for (const HostSystem s : {HostSystem::MacOS, HostSystem::Linux, HostSystem::Windows})
        if (const std::string suffix = deviceSuffix(s); endsWith(path, suffix))
            return std::string(path.substr(0, path.size() - suffix.size())) + deviceSuffix(system);
    if (endsWith(path, kDevicePart)) path.remove_suffix(kDevicePart.size());
    return std::string(path) + deviceSuffix(system);
}

DeviceLibrary::DeviceLibrary(calcu::machine::Catalogue& catalogue, std::function<std::string(const std::string&)> dataFolder)
    : m_catalogue(catalogue), m_dataFolder(std::move(dataFolder)) {}

void DeviceLibrary::addFolder(const std::string& folder) {
    if (folder.empty()) return;
    std::error_code ec;
    std::vector<std::string> files;
    const std::string suffix = deviceSuffix(thisSystem());
    for (fs::directory_iterator it(calcu::files::toPath(folder), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code ignored;
        if (!it->is_regular_file(ignored)) continue;
        std::string file = calcu::files::fromPath(it->path());
        if (endsWith(file, suffix)) files.push_back(std::move(file));
    }
    if (ec && ec != std::errc::no_such_file_or_directory)
        m_log->push_back({dev::LogLevel::Warning, "The devices in " + folder + " cannot be read: " + ec.message()});
    std::sort(files.begin(), files.end());
    for (const std::string& f : files)
        if (const Loaded l = add(f); !l.id) m_log->push_back({dev::LogLevel::Warning, l.problem});
}

DeviceLibrary::Loaded DeviceLibrary::add(const std::string& path) {
    const std::string file = deviceFileFor(path, thisSystem());
    std::error_code ec;
    const fs::path real = fs::canonical(calcu::files::toPath(file), ec);
    if (ec) return {std::nullopt, "The device " + file + " cannot be opened: " + ec.message() + "."};
    const std::string key = calcu::files::fromPath(real);
    if (const auto it = m_byFile.find(key); it != m_byFile.end()) return {it->second, {}};
    Opened o = openLibrary(key);
    if (!o.problem.empty()) return {std::nullopt, "The device " + file + " cannot be loaded: " + o.problem + "."};
    dev::DeviceTable table{};
    if (const std::string why = takeTable(o.table, table); !why.empty())
        return {std::nullopt, "The device " + file + " cannot be used: " + why + "."};
    Loaded l = addTable(table, file, std::move(o.library));
    if (l.id) m_byFile.emplace(key, *l.id);
    return l;
}

DeviceLibrary::Loaded DeviceLibrary::addTable(const dev::DeviceTable& given, const std::string& file,
                                              std::shared_ptr<const void> library) {
    auto data = std::make_shared<sharp::DeviceData>();
    if (const std::string why = takeTable(&given, data->table); !why.empty())
        return {std::nullopt, "The device " + file + " cannot be used: " + why + "."};
    const std::string name = data->name();
    if (const auto* there = m_catalogue.peripheral(PeripheralId{name})) {
        const auto* other = dynamic_cast<const sharp::DeviceData*>(there->productData.get());
        return {std::nullopt, "The device " + file + " is left out: there is already a " +
                                  (other ? "device named " + name + " (" + other->file + ")." : "peripheral named " + name + ".")};
    }
    data->library = std::move(library);
    data->file = file;
    data->dataFolder = [folder = m_dataFolder, name] { return folder ? folder(name) : std::string(); };
    data->log = [log = m_log, name](dev::LogLevel level, const std::string& text) { log->push_back({level, name + ": " + text}); };
    m_catalogue.addPeripheral(sharp::deviceDescriptor(std::move(data)));
    return {PeripheralId{name}, {}};
}

std::vector<DeviceLibrary::Line> DeviceLibrary::takeLog() {
    std::vector<Line> out;
    out.swap(*m_log);
    return out;
}

} // namespace cu1600
