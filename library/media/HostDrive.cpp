#include "media/HostDrive.hpp"

#include <filesystem>
#include <memory>
#include <utility>
#include <variant>

#include "files/Files.hpp"
#include "formats/Flow.hpp"
#include "presets/Reader.hpp"
#include "presets/Source.hpp"
#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"
#include "sessions/Payload.hpp"
#include "sessions/Value.hpp"

namespace calcu::media {

namespace {

using machine::Machine;
using sessions::Value;

const machine::PlacePath& placePath() {
    static const machine::PlacePath p{{machine::PlaceName{kHostDrivePlace}}};
    return p;
}

bool hasPlace(const machine::MachineDescriptor& d) {
    for (const auto& p : d.places)
        if (p.name.value == kHostDrivePlace) return true;
    return false;
}

bool plugged(const Machine& m) {
    for (const auto& e : m.plugged().byPlace)
        if (e.place == placePath() && e.peripheral.value == kHostDrive) return true;
    return false;
}

std::string folderOf(const Machine& m) {
    const auto* f = machine::first<HostDriveFolder>(m);
    return f ? f->folder() : std::string();
}

// The folder's own name, for Unmount "<name>".
std::string folderName(const std::string& folder) {
    std::filesystem::path p = files::toPath(folder);
    if (!p.has_filename()) p = p.parent_path();
    return files::fromPath(p.filename());
}

control::ProductEntry entry(const char* name, Value v) {
    return control::ProductEntry{name, sessions::valuePayload(name, std::move(v))};
}

} // namespace

bool hasHostDrive(const machine::Catalogue& cat) {
    for (const auto& d : cat.models())
        if (hasPlace(d)) return true;
    return false;
}

std::optional<std::string> noHostDrive(const Machine& m) {
    if (hasPlace(m.descriptor())) return std::nullopt;
    return "The " + m.model().value + " has no host drive.";
}

// ── HostDriveRules ──────────────────────────────────────────────────────

std::optional<std::string> HostDriveRules::unavailable(const control::EntryKey& key, const Machine& m) const {
    if (const auto* p = std::get_if<control::PlaceKey>(&key))
        if (!hostFolders_ && p->path == placePath()) return std::string(kNoHostFolderHere);
    return product_ ? product_->unavailable(key, m) : std::nullopt;
}

void HostDriveRules::productEntries(const Machine& m, const control::ControlState& s,
                                    std::vector<control::ProductEntry>& out) const {
    if (!hostFolders_) {   // no entries: the items are not there
        if (product_) product_->productEntries(m, s, out);
        return;
    }
    const std::optional<std::string> none = noHostDrive(m);
    Value::Object mount{{"available", Value(!none)}};
    if (none) mount.push_back({"reason", Value(*none)});
    out.push_back(entry(kHostDriveEntry, Value(std::move(mount))));
    const std::string folder = folderOf(m);
    Value::Object unmount{{"folder", Value(folder)}, {"available", Value(!folder.empty())}};
    if (folder.empty()) unmount.push_back({"reason", Value(kNoFolderMounted)});
    else unmount.push_back({"label", Value("Unmount \"" + folderName(folder) + "\"")});
    out.push_back(entry(kHostDriveFolderEntry, Value(std::move(unmount))));
    if (product_) product_->productEntries(m, s, out);
}

// ── HostDrivePart ───────────────────────────────────────────────────────

void HostDrivePart::attach(sessions::SessionSetup& setup) {
    // A build in another variant keeps the folder.
    control_.addCarry([](machine::PeripheralRequest& r, const machine::PlugEntry& e, Machine& m) {
        if (e.peripheral.value != kHostDrive) return;
        if (const std::string f = folderOf(m); !f.empty()) r.content = std::make_shared<HostDriveRequest>(f);
    });
    setup.command(kMountHostDriveCommand, [this](const Value& args, sessions::SessionContext& s) -> sessions::CommandOutcome {
        if (s.busy()) return sessions::Refused{sessions::kAnotherOperationRuns};
        Machine* m = s.machine();
        if (!m) return sessions::Refused{sessions::kNoMachine};
        if (auto none = noHostDrive(*m)) return sessions::Refused{*none};
        if (!hostFolders_) return sessions::Refused{kNoHostFolderHere};
        const std::string dir = sessions::textArg(args, "dir");
        startup::PlugChange ch;
        ch.place = placePath();
        if (dir.empty()) {
            if (!plugged(*m)) return sessions::Done{};
            ch.kind = startup::PlugChange::Kind::Detach;
        } else if (auto* f = machine::first<HostDriveFolder>(*m)) {
            f->setFolder(dir);   // another folder: a media swap
            s.log("Host drive: " + dir);
            return sessions::Done{};
        } else {
            ch.kind = startup::PlugChange::Kind::Attach;
            ch.request = control_.requestFor(ch.place, machine::PeripheralId{kHostDrive}, std::nullopt);
            ch.request.content = std::make_shared<HostDriveRequest>(dir);
        }
        if (auto refused = control_.check(*m, ch)) return sessions::Refused{refused->reason};
        return sessions::StartOperation{[this, ch](sessions::OperationContext& o) -> sessions::Task<sessions::OperationResult> {
            co_await control_.change(o, ch);
            co_return sessions::OperationResult{};
        }};
    });
}

// ── The preset key ──────────────────────────────────────────────────────

void addHostDriveKey(presets::Vocabulary& v, bool hostFolders) {
    v.add(presets::HeaderKeyDef{kHostDrive, [hostFolders](const formats::YamlNode& n, int line, presets::ReadContext& ctx) {
        if (!n.isMap() || n.map.size() != 1 || !n.find("folder")) {
            ctx.error(line, "host-drive: is { folder: <path> }.");
            return;
        }
        const std::string folder = formats::scalarText(*n.find("folder"));
        if (folder.empty()) {
            ctx.error(line, "host-drive: folder: needs a path.");
            return;
        }
        if (!hasPlace(ctx.model())) {
            ctx.error(line, "host-drive: is not available on the " + ctx.model().model.value + ".");
            return;
        }
        if (!hostFolders) {
            ctx.error(line, "The host drive is not available in this frontend.");
            return;
        }
        const std::string resolved = ctx.source().resolvedName(folder);
        const std::filesystem::path p = files::toPath(resolved);
        if (!p.is_absolute()) {
            ctx.error(line, "The preset " + ctx.source().name() + " was handed over without its folder, so the folder " +
                                folder + " it names cannot be used.");
            return;
        }
        std::error_code ec;
        if (!std::filesystem::is_directory(p, ec)) {
            ctx.error(line, "host-drive: the folder " + resolved + " does not exist.");
            return;
        }
        machine::PeripheralRequest r;
        r.place = placePath();
        r.peripheral = machine::PeripheralId{kHostDrive};
        r.content = std::make_shared<HostDriveRequest>(resolved);
        ctx.addPeripheral(std::move(r));
    }});
}

// ── The menu items ──────────────────────────────────────────────────────

void addHostDriveItems(shell::ShellProduct& p) {
    shell::ProductItem mount;
    mount.group = shell::MenuGroup::FileMedia;
    mount.id = kItemHostDrive;
    mount.label = "Host Drive…";
    mount.entry = kHostDriveEntry;
    mount.onlyWithEntry = true;
    p.items.push_back(std::move(mount));
    shell::ProductItem unmount;
    unmount.group = shell::MenuGroup::FileMedia;
    unmount.id = kItemUnmountHostDrive;
    unmount.label = "Unmount";
    unmount.entry = kHostDriveFolderEntry;
    unmount.onlyWithEntry = true;
    unmount.command = kMountHostDriveCommand;
    unmount.args = Value::object({{"dir", ""}});
    p.items.push_back(std::move(unmount));
    p.placesWithoutControl.insert(kHostDrivePlace);
}

} // namespace calcu::media
