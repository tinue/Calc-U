#include "app/SharpAppPart.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>

#include "Connector/SoftwareDefinedCard.hpp"
#include "Display/DisplayOutputText.hpp"
#include "Machine/SharpBuilder.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "Machine/SharpMachine.hpp"
#include "Machine/SharpRoms.hpp"
#include "MediaKinds1403.hpp"
#include "app/SharpDebuggerSetup.hpp"
#include "app/SharpMediaKinds.hpp"
#include "app/SharpPrinters.hpp"
#include "app/SharpTopics.hpp"
#ifndef __EMSCRIPTEN__
#include "app/SharpDapProduct.hpp"
#endif
#include "files/Files.hpp"
#include "media/Cassette.hpp"
#include "media/PresetMedia.hpp"
#include "peripherals/Controls.hpp"
#include "peripherals/RealTimeClock.hpp"
#include "peripherals/SerialPort.hpp"
#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"

namespace cu1600 {

using namespace calcu::machine;
namespace sessions = calcu::sessions;
namespace startup = calcu::startup;

namespace {

PlacePath placeOf(const char* place) { return PlacePath{{PlaceName{place}}}; }

// Which serial port gets which serial port file: the PC-1600's RS-232C and
// the CE-158's port, each for as long as it is there.
std::optional<std::string> serialFileFor(const CapabilityEntry& e) {
    if (const auto* c = std::get_if<ComponentOwner>(&e.owner); c && c->component.value == sharp::kRs232cComponent)
        return std::string(kRs232cLinkFile);
    if (const auto* p = std::get_if<PeripheralOwner>(&e.owner); p && p->peripheral.value == sharp::kCE158)
        return std::string(kCe158LinkFile);
    return std::nullopt;
}


// The catalogue with the module definitions, the bundled ones and the ROM
// modules of the set (the CE-502B), and the bundled RAM cards.
calcu::machine::Catalogue catalogueOf(const AppPaths& paths, Models models, const calcu::roms::RomSet* roms,
                                      std::vector<std::string>& problems) {
    calcu::machine::Catalogue c = familiesCatalogue(models);
    sharp::addModuleDefinitions(c, paths.bundledModulesDir(), &problems);
    if (roms) sharp::addModuleDefinitions(c, *roms);
    c1403::addRamCards(c, paths.bundledModulesDir());
    return c;
}

calcu::roms::LookupResult lookUp(const AppPaths& paths, Models models) {
    return lookUpRoms(calcu::roms::DirectoryBundle(calcu::files::toPath(paths.bundledRomsDir())), models);
}

// `problems` null: a host without the host drive, which bundles no ROM for it.
std::shared_ptr<const std::vector<std::uint8_t>> hostDriveRomOf(const AppPaths& paths, std::vector<std::string>* problems) {
    std::string why;
    auto rom = sharp::readHostDriveRom({paths.bundledHostDriveRomDir()}, &why);
    if (!rom && problems) problems->push_back("The host drive is off: its ROM cannot be read: " + why);
    return rom ? std::make_shared<const std::vector<std::uint8_t>>(std::move(*rom)) : nullptr;
}

using sessions::textArg;

} // namespace

SharpAppPart::SharpAppPart(Settings& settings, AppPaths& paths, SharpAppPartOptions options)
    : m_settings(settings),
      m_paths(paths),
      m_options(options),
      m_found(lookUp(paths, options.models)),
      m_hostDriveRom(hostDriveRomOf(paths, options.hostFolders ? &m_startProblems : nullptr)),
      m_catalogue(catalogueOf(paths, options.models, m_found.set.get(), m_startProblems)),
      m_devices(m_catalogue, [this](const std::string& name) { return deviceDataFolder(name); }),
      m_font(c1403::displayFont(m_found.set.get())),
      m_machines(m_catalogue, m_hostDriveRom, &m_devices),
      m_bundle(calcu::files::toPath(paths.bundledExamplesDir())),
      m_controlRules(SharpControlRules::Inputs{[this] { return ce1600pVariant(); }}),
      m_lib(librarySetup()) {}

// The bundled devices first: a file in the user's folder does not take their names.
void SharpAppPart::findDevices() {
    m_devices.addFolder(m_paths.bundledDevicesDir());
    m_devices.addFolder(m_paths.moreDevicesDir());
    if (const auto folder = m_paths.places().folder(calcu::settings::Folder::Devices)) m_devices.addFolder(*folder);
}

std::string SharpAppPart::deviceDataFolder(const std::string& name) const {
    const auto folder = m_paths.places().folder(calcu::settings::Folder::Devices);
    if (!folder || folder->empty()) return {};
    const std::filesystem::path p = calcu::files::toPath(*folder) / calcu::files::toPath(name + " data");
    std::error_code ec;
    std::filesystem::create_directories(p, ec);
    return ec ? std::string() : calcu::files::fromPath(p);
}

void SharpAppPart::logDevices() {
    if (!m_ctx) return;
    for (const auto& [level, text] : m_devices.takeLog()) {
        switch (level) {
            case calcu::device::LogLevel::Debug: m_ctx->appLog().debug(text); break;
            case calcu::device::LogLevel::Info: m_ctx->appLog().info(text); break;
            case calcu::device::LogLevel::Warning: m_ctx->appLog().warn(text); break;
            default: m_ctx->appLog().error(text); break;
        }
    }
}

calcu::parts::LibraryPartsSetup SharpAppPart::librarySetup() {
#ifndef __EMSCRIPTEN__
    findDevices();
#endif
    calcu::parts::LibraryPartsSetup s;
    s.machines = &m_machines;
    s.settings = &m_settings.file();
    s.paths = &m_paths.places();
    s.roms = m_found;
    s.typing = &familyTyping();
    s.hosting = m_options.hosting;
    s.hostLinks = [this](const CapabilityEntry& e) -> std::optional<std::string> {
        std::optional<std::string> file = serialFileFor(e);
        if (!file || !m_options.serialLinksOnRequest) return file;
        // Only a file asked for.
        if (std::find(m_requestedLinks.begin(), m_requestedLinks.end(), *file) == m_requestedLinks.end())
            return std::nullopt;
        return file;
    };
    s.serialLinkFolder = m_paths.places().serialLinkFolder();
    s.presetRules = &m_rules;
    s.bundle = &m_bundle;
    s.papers = sharpPrinterPapers();
    s.debugger = sharpDebuggerSetup();
    // The bundled templates beside the module definitions and RAM cards.
    s.mediaKinds = mediaKinds(m_paths.bundledModulesDir(), m_catalogue, m_paths.bundledFloppiesDir(),
                              m_paths.bundledCassettesDir());
    s.moduleListing = moduleListing();
    // The open part's product data.
    s.productName = "Calc-U-1600";
    s.presetExtensions = presetExtensions(m_catalogue);
    s.programLoader = [this](const ModelId& m) -> calcu::opening::ProgramLoader& {
        if (isSc61860(m)) return m_programLoader1403;
        return m_programLoader;
    };
    s.openLimits = calcu::opening::outsideLimits(kMaxOpenBytes);
    s.uploadFolder = m_options.uploadFolder;
    s.cacheFolder = m_options.cacheFolder;
    s.controlRules = &m_controlRules;
    s.hostFolders = m_options.hostFolders;
    s.hostDriveFolders.kind = [](const ModelId& m) { return std::string(openFolderKind(hostDriveFolder(m))); };
    if (m_options.rememberedFolders)
        s.hostDriveFolders.remembered = [this](const ModelId& m) {
            const OpenFolder kind = hostDriveFolder(m);
            const std::string folder = hostDriveStartFolder(m_settings, m_paths, kind);
            if (m_settings.file().text("folders", openFolderKind(kind)).empty()) {   // the app's own: made when needed
                std::error_code ec;
                std::filesystem::create_directories(calcu::files::toPath(folder), ec);
            }
            return folder;
        };
#ifndef __EMSCRIPTEN__
    m_dapProduct = std::make_shared<const calcu::dap::DapProduct>(sharpDapProduct(m_font));
    s.dap = m_dapProduct.get();
#endif
    return s;
}

SharpAppPart::~SharpAppPart() = default;

std::vector<sessions::SessionPart*> SharpAppPart::sessionParts(std::vector<sessions::SessionPart*> host,
                                                              std::vector<sessions::SessionPart*> after) {
    // The host calls AppSession::close() before it ends the session: the
    // media part writes what is pending.
    calcu::parts::SessionSlots slots;
    slots.host = std::move(host);
    slots.product = {this, &m_driveLog};
    slots.after = std::move(after);
    return m_lib.sessionParts(slots);
}

void SharpAppPart::notice(const std::string& sentence) {
    if (m_ctx) m_ctx->notice(sentence);
}

// ── SessionPart ─────────────────────────────────────────────────────────

void SharpAppPart::attach(sessions::SessionSetup& setup) {
    m_ctx = &setup.context();
    m_ms = &m_ctx->machineSession();
    for (const std::string& p : m_startProblems) m_ctx->appLog().warn(p);
    m_startProblems.clear();
    logDevices();

    m_serialTopic = &setup.stateTopic(topics::kSerialLinks);

    using sessions::Done;
    using sessions::Refused;
    using sessions::SessionContext;
    using sessions::Value;
    namespace c = commands;
    const char* busy = sessions::kAnotherOperationRuns;

    // The CE-1600P's ROM: a replace by the other variant, or the
    // choice for the next attach.
    setup.command(c::kCE1600PVariant, [this, busy](const Value& args, SessionContext& s) -> CommandOutcome {
        if (s.busy()) return Refused{busy};
        const std::string v = textArg(args, "version") == "old" ? "Old" : "New";
        Machine* m = machine();
        if (!m || !ce1600pAttached()) {
            m_ce1600pChoice = v;
            refreshTopics();
            return Done{};
        }
        if (v == ce1600pVariant()) return Done{};
        m_ce1600pChoice = v;
        startup::PlugChange ch;
        ch.kind = startup::PlugChange::Kind::Replace;
        ch.place = placeOf(sharp::kPrinter);
        ch.request = machineControl().requestFor(ch.place, PeripheralId{sharp::kCE1600P}, VariantId{v});
        if (auto refused = machineControl().check(*m, ch)) return Refused{refused->reason};
        // The disk and the cassette stay in the new CE-1600P, the disk with the
        // same side up.
        struct Held {
            std::string word;
            calcu::media::Binding binding;
            calcu::media::Content content;
        };
        auto held = std::make_shared<std::vector<Held>>();
        for (const char* word : {"floppy", "cassette"}) {
            m_lib.media().flush(s, word);
            const calcu::media::Binding* b = m_lib.media().bindingOf(word);
            if (!b) continue;
            calcu::media::Content content = b->content;
            for (const auto& e : m->capabilities(calcu::media::MediaPlace::kKind))
                if (auto* cap = calcu::machine::capabilityAs<calcu::media::MediaPlace>(*m, e.id);
                    cap && cap->side() && (cap->id().value == "floppy") == (std::string(word) == "floppy"))
                    content = cap->content();
            held->push_back(Held{word, *b, content});
        }
        return change(std::move(ch), [this, held] {
            for (Held& h : *held)
                if (h.content && m_ctx) m_lib.media().insert(*m_ctx, h.word, h.binding, h.content, h.binding.side.value_or(0));
        });
    });
}

sessions::CommandOutcome SharpAppPart::change(startup::PlugChange ch, std::function<void()> after) {
    return sessions::StartOperation{[this, ch, after](sessions::OperationContext& o) -> sessions::Task<sessions::OperationResult> {
        co_await machineControl().change(o, ch);
        if (after) after();
        co_return sessions::OperationResult{};
    }};
}

void SharpAppPart::afterCall(sessions::SessionContext&, calcu::pacing::WallTime) {
    logDevices();
    refreshTopics();
}

void SharpAppPart::machineChanged(sessions::SessionContext&) {
    if (!m_ms || m_ms->generation() == m_seenGeneration) return;
    m_seenGeneration = m_ms->generation();
    followNewMachine();
    refreshTopics();
}

void SharpAppPart::followNewMachine() {
    const Machine* m = machine();
    if (!m) return;
    const std::string before = m_lastModel;
    m_lastModel = m->descriptor().model.value;
    const auto& built = machineControl().lastBuild();
    const startup::BuildOrigin origin = built ? built->origin : startup::BuildOrigin::Start;
    switch (origin) {
        case startup::BuildOrigin::VariantSwitch:
            // The plugs and the media went along (the media part).
            return;
        case startup::BuildOrigin::Preset:
        case startup::BuildOrigin::StartupPreset:
            if (before != m_lastModel) m_ce1600pChoice = "New";
            return;
        case startup::BuildOrigin::Start:
        case startup::BuildOrigin::ModelSwitch:
            // Nothing of the old machine is kept.
            m_ce1600pChoice = "New";
            return;
    }
}

void SharpAppPart::operationEnded(sessions::SessionContext&) {
    if (Machine* m = machine()) m_lib.peripherals().hostLinks().machineChanged(*m);   // a CE-158 plugged in
    refreshTopics();
}

void SharpAppPart::refreshTopics() {
    if (!m_serialTopic) return;
    auto links = std::make_shared<SerialLinksPayload>();
    links->rs232c = serialLinkStatus();
    links->ce158 = ce158SerialLinkStatus();
    links->moves = m_serialMoves;
    m_serialTopic->set(std::move(links));
}

// ── The machine ─────────────────────────────────────────────────────────

ModelId SharpAppPart::model() const {
    if (const Machine* m = machine()) return m->descriptor().model;
    return m_settings.startupModel();
}

std::string SharpAppPart::ce1600pVariant() const {
    if (const Machine* m = machine())
        for (const auto& e : m->plugged().byPlace)
            if (e.peripheral.value == sharp::kCE1600P) return e.variant && e.variant->value == "Old" ? "Old" : "New";
    return m_ce1600pChoice;
}

std::string SharpAppPart::requestSerialLink(const std::string& fileName) {
    if (std::find(m_requestedLinks.begin(), m_requestedLinks.end(), fileName) == m_requestedLinks.end())
        m_requestedLinks.push_back(fileName);
    if (Machine* m = machine()) m_lib.peripherals().hostLinks().machineChanged(*m);
    for (const auto& st : m_lib.peripherals().hostLinks().status())
        if (st.fileName == fileName) return st.path;
    return {};
}

bool SharpAppPart::serialLinked(const std::string& fileName) const {
    if (m_options.serialLinksOnRequest &&
        std::find(m_requestedLinks.begin(), m_requestedLinks.end(), fileName) == m_requestedLinks.end())
        return false;
    for (const auto& st : m_lib.peripherals().hostLinks().status())
        if (st.fileName == fileName) return true;
    return false;
}

void SharpAppPart::refreshSerialLinkDirectory() {
    m_lib.peripherals().hostLinks().moveTo(m_paths.places().serialLinkFolder());
    ++m_serialMoves;
    refreshTopics();
}

namespace {

std::string linkPath(const calcu::peripherals::HostLinks& links, const char* file) {
    for (const auto& s : links.status())
        if (s.fileName == file && s.open) return s.path;
    return {};
}

} // namespace

std::string SharpAppPart::serialLinkStatus() const {
    return linkPath(const_cast<SharpAppPart*>(this)->m_lib.peripherals().hostLinks(), kRs232cLinkFile);
}

std::string SharpAppPart::ce158SerialLinkStatus() const {
    return linkPath(const_cast<SharpAppPart*>(this)->m_lib.peripherals().hostLinks(), kCe158LinkFile);
}

double SharpAppPart::clockHz() const {
    if (const Machine* m = machine()) return static_cast<double>(m->descriptor().tickRate);
    return static_cast<double>(m_catalogue.model(model())->tickRate);
}

// ---- Output ----

bool SharpAppPart::lcdText(const DisplayOutput& output, LcdText* out) const {
    Machine* m = machine();
    if (!m) return false;
    if (!isSc61860(m->model())) {
        *out = displayText(*m, output);
        return true;
    }
    const calcu::harness::DisplayText t = familyDisplayText(*m, output, m_font);
    *out = LcdText{};
    out->rows = out->plainRows = t.rows;
    for (const auto& i : t.indicators) out->status.push_back(i.first);
    out->unparsed = t.notText;
    out->poweredOn = t.on;
    return true;
}

GrayImage SharpAppPart::screenImage(const DisplayOutput& output) const {
    const std::optional<ScreenSizeMm> size = screenSize(model());
    if (!machine() || !size) return GrayImage{};
    return renderLcdImage(lcdBitmapOf(output), *size);
}

// ---- Module YAML ----

std::vector<std::uint8_t> SharpAppPart::debugSlotCardImage(int slot, int* bankCount) const {
    *bankCount = -1;
    auto* k = kind<sharp::ModuleImages>();
    return k ? k->slotImage(slot, bankCount) : std::vector<std::uint8_t>{};
}

// ---- Expansion slots ----

int SharpAppPart::slotCount() const {
    const Machine* m = machine();
    if (!m) return 0;
    int n = 0;
    for (const auto& p : m->descriptor().places)
        if (p.name.value == sharp::kSlot1 || p.name.value == sharp::kSlot2) ++n;
    return n;
}

std::string SharpAppPart::slotModuleName(int slot) const {
    // What the slot shows now (plugged(): a module still waiting for the off
    // point too); the PC-1500 has one slot.
    if (slot < 1 || slot > slotCount()) return {};
    return pluggedAt(slot == 2 ? sharp::kSlot2 : sharp::kSlot1);
}

// ---- Peripherals ----

std::string SharpAppPart::pluggedAt(const char* place) const {
    const Machine* m = machine();
    if (!m) return {};
    for (const auto& e : m->plugged().byPlace)
        if (e.place.steps.size() == 1 && e.place.steps[0].value == place) return e.peripheral.value;
    return {};
}

bool SharpAppPart::ce150Attached() const { return pluggedAt(sharp::kPrinter) == sharp::kCE150; }

bool SharpAppPart::ce1600pAttached() const { return pluggedAt(sharp::kPrinter) == sharp::kCE1600P; }

bool SharpAppPart::ce158Attached() const { return pluggedAt(sharp::kInterface) == sharp::kCE158; }

std::vector<std::uint8_t> SharpAppPart::drainCE158PrinterOutput() {
    auto* port = kind<sharp::Ce158PrinterPort>();
    return port ? port->drain() : std::vector<std::uint8_t>{};
}

// ---- Payloads ----

sessions::Value SerialLinksPayload::toValue() const {
    return sessions::Value::object({{"rs232c", rs232c}, {"ce158", ce158}, {"moves", static_cast<std::int64_t>(moves)}});
}

} // namespace cu1600
