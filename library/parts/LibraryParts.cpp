#include "parts/LibraryParts.hpp"

#ifndef __EMSCRIPTEN__
#include "dap/DapPart.hpp"
#endif

#include "files/Files.hpp"
#include "media/HostDrive.hpp"
#include "media/PresetMedia.hpp"
#include "opening/ProgramSection.hpp"
#include "settings/Startup.hpp"
#include <filesystem>

namespace calcu::parts {

namespace {

// The folder for screenshots (the places'), made when a step needs it; none
// where there is none (the Web: a download).
std::function<std::optional<std::string>()> screenshotFolderOf(const settings::Paths& places) {
    return [&places]() -> std::optional<std::string> {
        std::optional<std::string> folder = places.screenshotFolder();
        if (!folder || folder->empty()) return std::nullopt;
        std::error_code ec;
        std::filesystem::create_directories(files::toPath(*folder), ec);
        return folder;
    };
}

// The trace folder and its limit from the host's places and settings, read
// at each trace start, the folder made and written once (Paths::ensure),
// for every product.
debugger::DebuggerSetup withTraces(debugger::DebuggerSetup d, const LibraryPartsSetup& s) {
    const settings::SettingsFile* file = s.settings;
    d.trace.folder = debugger::traceFolderOf(*s.paths);
    d.trace.limitMb = [file] { return static_cast<long>(file->integer("trace", "max-file-size-mb")); };
    if (d.product.empty()) d.product = s.productName;
    // The console's mini-assembler assembles with the program loader's
    // assembler: the plain file, no debug info.
    if (s.programLoader && !d.miniAsm.assemble) {
        d.miniAsm.assemble = [loader = s.programLoader](const machine::ModelId& model, const std::string& path,
                                                        const debugger::AsmRead& read) -> std::optional<debugger::AsmAnswer> {
            const std::optional<opening::Assembly> a = loader(model).assemble(path, "bin", false, read, {});
            if (!a) return std::nullopt;
            debugger::AsmAnswer out;
            out.ok = a->ok;
            out.rendered = a->rendered;
            for (const opening::AssemblyDiagnostic& dg : a->diagnostics) out.diagnostics.push_back({dg.severity, dg.file, dg.line});
            for (const opening::AssembledFile& f : a->files) out.files.push_back({f.path, f.bytes});
            return out;
        };
    }
    return d;
}

std::vector<machine::PeripheralId> printersOf(const std::vector<paper::PrinterPaper>& papers) {
    std::vector<machine::PeripheralId> out;
    for (const auto& p : papers) out.push_back(p.printer);
    return out;
}

// The control state lists what the machine control can run.
control::Runnable runnableOf(const startup::MachineControl& c) {
    control::Runnable r;
    r.model = [&c](const machine::ModelId& m) { return c.runnable(m); };
    r.modelMissing = [&c](const machine::ModelId& m) { return c.hostDraws(m) ? c.cannotRun(m) : std::nullopt; };
    r.variant = [&c](const machine::ModelId& m, const std::optional<machine::VariantId>& v) { return c.runnable(m, v); };
    r.peripheral = [&c](const machine::PeripheralId& p, const std::optional<machine::VariantId>& v) {
        return c.runnable(p, v);
    };
    return r;
}

} // namespace

LibraryParts::LibraryParts(LibraryPartsSetup s)
    : setup_(std::move(s)), machineControl_(*setup_.machines, setup_.roms, setup_.hostDraws) {
    const machine::Catalogue& catalogue = setup_.machines->catalogue();
    const settings::Paths& places = *setup_.paths;
    typing_ = std::make_unique<typing::TypingPart>(*setup_.typing, setup_.hosting);
    peripherals_ = std::make_unique<peripherals::PeripheralsPart>(setup_.hostLinks, setup_.serialLinkFolder);
    presets_ = std::make_unique<presets::PresetsPart>(
        presets::PresetsSetup{&catalogue, setup_.presetRules, &machineControl_, typing_.get(), setup_.bundle,
                              places.hostDirs().home, screenshotFolderOf(places), setup_.cacheFolder});
    startup_ = std::make_unique<startup::StartupPart>(
        startup::StartupSetup{machineControl_, *setup_.settings, presets_.get(), setup_.productName});
    paper_ = std::make_unique<paper::PaperPart>(catalogue, setup_.papers, machineControl_);
    paper::addPaperSteps(presets_->vocabulary(), *paper_);
    debugger_ = std::make_unique<debugger::DebuggerPart>(withTraces(setup_.debugger, setup_));
#ifndef __EMSCRIPTEN__
    if (setup_.dap) {
        dap::DapDeps deps;
        deps.product = setup_.dap;
        deps.debugger = debugger_.get();
        deps.typing = typing_.get();
        deps.presets = presets_.get();
        deps.control = &machineControl_;
        deps.settings = setup_.settings;
        deps.bundle = setup_.bundle;
        dap_ = std::make_shared<dap::DapPart>(deps);
    }
#endif
    debugger::addDebuggerSteps(presets_->vocabulary(), *debugger_);
    media::MediaSetup m;
    m.kinds = setup_.mediaKinds;
    m.paths = &places;
    m.listing = setup_.moduleListing;
    m.catalogue = &catalogue;
    m.control = &machineControl_;
    m.files = setup_.mediaFiles;
    media_ = std::make_unique<media::MediaPart>(std::move(m));
    media::addMediaToPresets(presets_->vocabulary(), *media_);
    presets_->vocabulary().setPeripheralFile(
        [&machines = *setup_.machines](const std::string& path) { return machines.isPeripheralFile(path); },
        [&machines = *setup_.machines](const std::string& path, std::string* problem) {
            startup::ProductMachines::FromFile f = machines.peripheralFromFile(path);
            *problem = std::move(f.problem);
            return f.id;
        });
    if (setup_.programLoader) {
        program_ = std::make_unique<opening::ProgramPart>(
            setup_.programLoader,
            [file = setup_.settings] { return machine::ModelId{settings::startupModel(*file)}; }, *typing_,
            *setup_.presetRules);
        opening::addProgramSection(presets_->vocabulary(), setup_.programLoader, program_.get());
        presets_->onBuilt([program = program_.get()] { program->clearInspector(); });
    }
    opening::OpenSetup open;
    open.productName = setup_.productName;
    open.presets = presets_.get();
    open.presetExtensions = setup_.presetExtensions;
    open.media = media_.get();
    open.kinds = setup_.fileKinds;
    if (program_)
        for (opening::FileKind* k : program_->fileKinds()) open.kinds.push_back(k);
    open.maxBytes = setup_.openLimits;
    open.uploadFolder = setup_.uploadFolder;
    open.cacheFolder = setup_.cacheFolder;
    open.settings = setup_.settings;
    open_ = std::make_unique<opening::OpenPart>(std::move(open));
    // The media places' refusals in front of the product's control rules;
    // the host drive, where the product has one: its command, preset key and
    // control entries (in front of both).
    mediaPlaceRules_ = std::make_unique<media::MediaPlaceRules>(setup_.controlRules);
    const control::ControlRules* rules = mediaPlaceRules_.get();
    if (media::hasHostDrive(catalogue)) {
        hostDrive_ = std::make_unique<media::HostDrivePart>(machineControl_, setup_.hostFolders, setup_.hostDriveFolders);
        media::addHostDriveKey(presets_->vocabulary(), setup_.hostFolders);
        hostDriveRules_ = std::make_unique<media::HostDriveRules>(rules, catalogue, setup_.hostFolders);
        rules = hostDriveRules_.get();
    }
    control_ = std::make_unique<control::ControlPart>(
        control::ControlSetup{&catalogue, printersOf(setup_.papers), rules, runnableOf(machineControl_), setup_.settings});
}

LibraryParts::~LibraryParts() = default;

std::vector<sessions::SessionPart*> LibraryParts::sessionParts(const SessionSlots& slots) {
    std::vector<sessions::SessionPart*> parts{control_.get()};
    parts.insert(parts.end(), slots.host.begin(), slots.host.end());
    parts.push_back(typing_.get());
    parts.push_back(peripherals_.get());
    parts.push_back(presets_.get());
    parts.push_back(startup_.get());
    parts.push_back(media_.get());
    if (hostDrive_) parts.push_back(hostDrive_.get());
    if (program_) parts.push_back(program_.get());
    parts.insert(parts.end(), slots.fileKinds.begin(), slots.fileKinds.end());
    parts.push_back(open_.get());
    parts.push_back(paper_.get());
    parts.push_back(debugger_.get());
#ifndef __EMSCRIPTEN__
    if (dap_) parts.push_back(dap_.get());
#endif
    parts.insert(parts.end(), slots.product.begin(), slots.product.end());
    parts.insert(parts.end(), slots.after.begin(), slots.after.end());
    return parts;
}

} // namespace calcu::parts
