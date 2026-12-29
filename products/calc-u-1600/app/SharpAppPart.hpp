#pragma once
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Display/LcdScreenshot.hpp"
#include "Display/LcdText.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "Machine/SharpProductKinds.hpp"
#include "PC1500/PC1500Variant.hpp"
#include "TraceTypes.hpp"
#include "DisplayFont1403.hpp"
#include "DriveLog1403.hpp"
#include "Loader1403.hpp"
#include "app/AppPaths.hpp"
#include "app/Families.hpp"
#include "app/PacingProfiles.hpp"
#include "app/Settings.hpp"
#include "app/SharpControlRules.hpp"
#include "app/SharpFileKinds.hpp"
#include "app/SharpProgramLoader.hpp"
#include "control/ControlPart.hpp"
#include "debugger/DebuggerPart.hpp"
#include "app/SharpTopics.hpp"
#include "app/SharpTyping.hpp"
#include "machine/Catalogue.hpp"
#include "machine/Machine.hpp"
#include "media/MediaPart.hpp"
#include "opening/OpenPart.hpp"
#include "paper/PaperPart.hpp"
#include "parts/LibraryParts.hpp"
#include "peripherals/PeripheralsPart.hpp"
#include "presets/PresetsPart.hpp"
#include "presets/Source.hpp"
#include "startup/StartupPart.hpp"
#include "roms/Lookup.hpp"
#include "sessions/AppSession.hpp"
#include "sessions/MachineSession.hpp"
#include "sessions/SessionPart.hpp"

class ExpansionCard;

namespace calcu::dap {
class DapPart;
struct DapProduct;
}

namespace cu1600 {


// What an operation reports: ok, or why not (a sentence for the user).
struct OpResult {
    bool ok = true;
    std::string error;
    static OpResult fail(std::string why) { return OpResult{false, std::move(why)}; }
};

// What differs by frontend: a browser cannot mount a
// host folder.
struct SharpAppPartOptions {
    bool hostFolders = true;
    // A device that works with a folder gets the settings' when none was
    // chosen (the app; not the harness and the tests).
    bool rememberedFolders = false;
    // The harness: typing in emulated time, no serial port file
    // unless asked for (requestSerialLink).
    calcu::sessions::Hosting hosting = calcu::sessions::Hosting::Paced;
    bool serialLinksOnRequest = false;
    // The harness: Models::All.
    Models models = Models::Drawn;
    // The Web: where several files of Load Preset… become one folder;
    // unset: none.
    std::optional<std::string> uploadFolder;
    // The Web: the file cache (files/FileCache); unset: none.
    std::optional<std::string> cacheFolder;
};

// ── SharpAppPart: Calc-U-1600's app layer in the library's app session ───
//
// The library's app session holds the machine session, the pacer,
// the operations, busy, sound and the messages. This part brings the
// library's parts Calc-U-1600 uses and what only Calc-U-1600 has:
// - the library's parts (parts::LibraryParts, which builds, wires and
//   orders them) on the data of both families of machines, the PC-1500/1600
//   and the SC61860 models (app/Families: the catalogue, the ROM lookup, the
//   machines, typing and the preset rules by model), the serial port files,
//   the bundle file of examples/, the printers' papers (app/SharpPrinters), the
//   debugger (app/SharpDebuggerSetup), the kinds of medium
//   (app/SharpMediaKinds), the open part's data (app/SharpFileKinds), the
//   program loaders by model (app/SharpProgramLoader, sc61860's Loader1403:
//   the library's program part, file kinds and preset section `program:` on
//   them), the rules of the control state (app/SharpControlRules); after
//   them the DAP server, this part and the CE-140F host drive's log
//   (sc61860's DriveLog1403);
// - the product's command that needs its own data, a
//   MachineControl::change: `c1600.ce1600p-variant` (SharpTopics.hpp);
// - the product's topic `c1600.serial-links`.
//
// The host builds it, hands sessionParts() (every part, the ControlPart
// first, its own among them) to its AppSessionSetup (and the part to
// AppSessionSetup::owned), then sends
// `start`. Single-threaded: on
// the session's thread.
class SharpAppPart final : public calcu::sessions::SessionPart {
public:
    SharpAppPart(Settings& settings, AppPaths& paths, SharpAppPartOptions options = {});
    ~SharpAppPart();
    SharpAppPart(const SharpAppPart&) = delete;
    SharpAppPart& operator=(const SharpAppPart&) = delete;

    // Every part of the session in the one order (parts::LibraryParts): the
    // control part, the host's `host`, the library's with the program part
    // before the open part, the DAP server and this part, then the host's `after`.
    std::vector<calcu::sessions::SessionPart*> sessionParts(std::vector<calcu::sessions::SessionPart*> host = {},
                                                            std::vector<calcu::sessions::SessionPart*> after = {});

    Settings& settings() { return m_settings; }
    AppPaths& paths() { return m_paths; }
    // The media (modules, disks, cassettes): the topic `media`, the
    // commands `media.*`, autosave (app/SharpMediaKinds for the formats).
    calcu::media::MediaPart& mediaPart() { return m_lib.media(); }
    // The program loading (opening/ProgramPart): `program-kind`,
    // `code-plan`, `load-basic`, `load-code`.
    calcu::opening::ProgramPart& programPart() { return *m_lib.program(); }
    // The open part: `open`, `open-would-take` (a Web host's upload folder:
    // SharpAppPartOptions::uploadFolder).
    calcu::opening::OpenPart& openPart() { return m_lib.open(); }
    // The typing part: frontends send its commands (host-key-down,
    // screen-key-down, paste, ...); the debugger's auto-start types its line
    // through the engine directly (not a user key, so not dropped while busy).
    calcu::typing::TypingPart& typingPart() { return m_lib.typing(); }
    // The papers of the printers: kept from the start of the
    // session to its end, whatever machine runs.
    calcu::paper::PaperPart& paperPart() { return m_lib.paper(); }
    // The library's debugger: the run control, the trace session,
    // the topics run-state and trace.
    calcu::debugger::DebuggerPart& debuggerPart() { return m_lib.debugger(); }
    // The preset loader (load-preset, check-preset, preset-list).
    calcu::presets::PresetsPart& presetsPart() { return m_lib.presets(); }
    const calcu::presets::PresetBundle& presetBundle() const { return m_bundle; }
    FamilyPresetRules& presetRules() { return m_rules; }
    // The DAP server (library/dap/); nullptr in a Web build,
    // which has none. The host hands it its socket (setTransport).
    calcu::dap::DapPart* dapPart() { return m_lib.dap(); }
    // The machine control (builds, plug changes).
    calcu::startup::MachineControl& machineControl() { return m_lib.control(); }
    // The library's parts (the harness takes them from the app layer).
    calcu::parts::LibraryParts& libraryParts() { return m_lib; }
    // With serialLinksOnRequest, the serial port file of
    // `fileName` ("calcu1600-ce158.serial", "calcu1600-rs232c.serial") is made
    // from now on; its path, or empty where the host has no pseudo-terminals.
    std::string requestSerialLink(const std::string& fileName);
    bool serialLinked(const std::string& fileName) const;

    // ---- SessionPart ----
    void attach(calcu::sessions::SessionSetup&) override;
    void afterCall(calcu::sessions::SessionContext&, calcu::pacing::WallTime) override;
    void machineChanged(calcu::sessions::SessionContext&) override;
    void operationEnded(calcu::sessions::SessionContext&) override;

    // ---- The machine ----
    calcu::machine::Machine* machine() const { return m_ms ? m_ms->machine() : nullptr; }
    bool hasLiveMachine() const { return machine() != nullptr; }
    // The running model (the startup model before the first build).
    calcu::machine::ModelId model() const;
    bool isPC1600() const { return model().value == sharp::kPC1600; }
    // The CE-1600P's variant ("New", "Old"): the plugged one's, else the
    // choice kept for the next attach.
    std::string ce1600pVariant() const;
    double clockHz() const;
    const calcu::machine::Catalogue& catalogue() const { return m_catalogue; }
    const std::shared_ptr<const calcu::roms::RomSet>& romSet() const { return m_found.set; }
    // The one lookup at the start.
    const calcu::roms::LookupResult& romLookup() const { return m_found; }

    // The SC61860 models' display font, of the ROM set.
    const c1403::DisplayFont1403& displayFont() const { return m_font; }

    // The LCD as text and as a screen image, from a display output of the
    // `display` topic (a PC-1500 or PC-1600 supplies its font and the cursor
    // RAM). No image where the size of the real display is not known
    // (hasScreenImage).
    bool lcdText(const calcu::machine::DisplayOutput& output, LcdText* out) const;
    GrayImage screenImage(const calcu::machine::DisplayOutput& output) const;
    bool hasScreenImage() const { return screenSize(model()).has_value(); }

    // ---- Expansion slots ----
    int slotCount() const;
    // The module in a slot (from 1), by its name; empty when none.
    std::string slotModuleName(int slot) const;

    // ---- Serial ports ----
    void refreshSerialLinkDirectory();
    std::string serialLinkStatus() const;
    std::string ce158SerialLinkStatus() const;

    // ---- Module YAML (the INSPECTOR's views are the library's requests) ----
    std::vector<std::uint8_t> debugSlotCardImage(int slot, int* bankCount) const;

    // ---- Peripherals (what is plugged in) ----
    bool ce150Attached() const;
    bool ce1600pAttached() const;
    bool ce158Attached() const;
    std::vector<std::uint8_t> drainCE158PrinterOutput();

private:
    using CommandOutcome = calcu::sessions::CommandOutcome;
    calcu::parts::LibraryPartsSetup librarySetup();   // the constructor's, on the members before m_lib
    // A plug change of a product command as an operation.
    CommandOutcome change(calcu::startup::PlugChange ch, std::function<void()> after = {});
    void refreshTopics();
    void logDevices();   // what the devices wrote, into the app log
    void findDevices();
    std::string deviceDataFolder(const std::string& name) const;
    void notice(const std::string& sentence);
    // The model and the counters of the machine topic follow a new machine.
    void followNewMachine();
    std::string pluggedAt(const char* place) const;
    template <class K> K* kind() const { return machine() ? calcu::machine::first<K>(*machine()) : nullptr; }

    Settings& m_settings;
    AppPaths& m_paths;

    SharpAppPartOptions m_options;
    std::string m_lastModel;   // the model of the last build (followNewMachine)
    // The CE-1600P's ROM chosen while none is plugged in, until
    // the product quits or the model is switched.
    std::string m_ce1600pChoice = "New";

    // What failed while the members below were made (a module definition,
    // the host drive's ROM), for the app log once a session is attached.
    std::vector<std::string> m_startProblems;
    // The one lookup, at the start: the whole full set
    // or nothing. The host drive's ROM is bundled beside it.
    calcu::roms::LookupResult m_found;
    std::shared_ptr<const std::vector<std::uint8_t>> m_hostDriveRom;
    // The catalogue with the module definitions (the bundled ones and the
    // set's CE-502B) and the bundled RAM cards.
    calcu::machine::Catalogue m_catalogue;
    DeviceLibrary m_devices;   // puts the compiled devices into it

    calcu::sessions::SessionContext* m_ctx = nullptr;
    calcu::sessions::MachineSession* m_ms = nullptr;
    std::vector<std::string> m_requestedLinks;   // serialLinksOnRequest: the files asked for
    std::uint64_t m_seenGeneration = 0;

    // The product's data for the library's parts.
    c1403::DisplayFont1403 m_font;   // before what reads it
    FamilyMachines m_machines;
    FamilyPresetRules m_rules{m_font};
    calcu::presets::DirectoryPresetBundle m_bundle;
    SharpProgramLoader m_programLoader;
    c1403::Loader1403 m_programLoader1403;
    c1403::DriveLogPart1403 m_driveLog;
    std::shared_ptr<const calcu::dap::DapProduct> m_dapProduct;   // null on the Web
    SharpControlRules m_controlRules;
    calcu::parts::LibraryParts m_lib;

    // The topics (attach).
    calcu::sessions::StateTopic* m_serialTopic = nullptr;
    std::uint64_t m_serialMoves = 0;
};

} // namespace cu1600
