#include "Machine/Pc1403Machine.hpp"

#include "Ce140f/HostFolderVolume.hpp"
#include "Machine/Catalogue1403.hpp"
#include "files/Files.hpp"

using namespace calcu::machine;

namespace c1403 {

namespace {

// The key scan routine of the CPU ROM [ROM:pc1403/introm.bin@0E68]: while the
// ROM keeps calling it, it reads the keyboard as input.
constexpr std::uint16_t kKeyScan = 0x0E68;
// Its return (the routine's only RTN).
constexpr std::uint16_t kKeyScanReturn = 0x0EC6;
// The key held with the RESET button so that the ROM keeps the RAM.
constexpr const char* kResetKey = "cce";
// Ready for this long after the last scan (the ROM scans several times a second).
constexpr Ticks kScanWindow = Board1403::kCyclesPerSecond / 20;
// A switched-off machine advances in steps of 2 ms.
constexpr int kOffStep = static_cast<int>(Board1403::kCyclesPerSecond / 500);
const CapabilityId kControlsId{"keyboard/controls"};
const CapabilityId kProgramMemoryId{"cpu/program-memory"};
const CapabilityId kInspectorId{"cpu/inspector"};
const CapabilityId kHostDriveFolderId{"host-drive/host-drive-folder"};
const CapabilityId kPrinterControlsId{"printer/controls"};
const CapabilityId kPrinterPaperId{"printer/paper-output"};
const CapabilityId kPrinterCassetteId{"printer/media-place/cassette-recorder"};
const CapabilityId kPrinterTapeId{"printer/tape-deck"};

std::span<const std::uint8_t> spanOf(const std::vector<std::uint8_t>* v) {
    return v ? std::span<const std::uint8_t>(*v) : std::span<const std::uint8_t>();
}

} // namespace

Pc1403Machine::Pc1403Machine(MachineDescriptor d, std::size_t ramBytes, std::uint16_t traceModel,
                             const std::array<const std::vector<std::uint8_t>*, 5>& images, int soundRate)
    : Sc61860Machine(std::move(d), std::nullopt, traceModel), board_(ramBytes, soundRate), memory_(board_, ramBytes),
      inspector_(board_, ramBytes, [this] { return port11Plugs(); }),
      controls_(controls(), [this](const ControlId&, bool on) { powerSwitch(on); }) {
    folderFace_.m = logFace_.m = this;
    tapeFace_.m = this;
    board_.loadRoms(spanOf(images[0]), {spanOf(images[1]), spanOf(images[2]), spanOf(images[3]), spanOf(images[4])});
    board_.coldStart();
    controls_.restore({SwitchPosition{ControlId{kPowerSwitch}, true}});   // a new machine is switched on
}

std::vector<ControlDescriptor> Pc1403Machine::controls() {
    return {ControlDescriptor{ControlId{kPowerSwitch}, ControlForm::Switch, "POWER"}};
}

std::vector<CapabilityEntry> Pc1403Machine::capabilities() const {
    std::vector<CapabilityEntry> out = Sc61860Machine::capabilities();
    out.push_back(CapabilityEntry{calcu::peripherals::Controls::kKind, kControlsId, ComponentOwner{ComponentId{"keyboard"}}});
    out.push_back(CapabilityEntry{ProgramMemory::kKind, kProgramMemoryId, ComponentOwner{ComponentId{"cpu"}}});
    out.push_back(CapabilityEntry{calcu::debugger::InspectorViews::kKind, kInspectorId, ComponentOwner{ComponentId{"cpu"}}});
    for (const auto& c : driveCaps_) out.push_back(c.entry);
    if (printerEntry_) {
        const PeripheralOwner owner{printerEntry_->peripheral, printerEntry_->place};
        out.push_back(CapabilityEntry{calcu::peripherals::Controls::kKind, kPrinterControlsId, owner});
        out.push_back(CapabilityEntry{calcu::paper::PaperOutput::kKind, kPrinterPaperId, owner});
        out.push_back(CapabilityEntry{calcu::media::MediaPlace::kKind, kPrinterCassetteId, owner});
        out.push_back(CapabilityEntry{calcu::peripherals::TapeDeckAccess::kKind, kPrinterTapeId, owner});
    }
    return out;
}

Capability* Pc1403Machine::capability(const CapabilityId& id) {
    if (id == kControlsId) return &controls_;
    if (id == kProgramMemoryId) return &memory_;
    if (id == kInspectorId) return &inspector_;
    if (printer_ && id == kPrinterControlsId) return &printer_->controls();
    if (printer_ && id == kPrinterPaperId) return static_cast<calcu::paper::PaperOutput*>(printer_.get());
    if (printer_ && id == kPrinterCassetteId) return cassette_.get();
    if (printer_ && id == kPrinterTapeId) return &tapeFace_;
    for (const auto& c : driveCaps_)
        if (c.entry.id == id) return c.target;
    return Sc61860Machine::capability(id);
}

// ── The drives on the 11-pin port ───────────────────────────────────────

Pc1403Machine::DriveUnit::DriveUnit()
    : drive([this](const std::string& line, std::uint8_t status) {
          lines.push_back(DriveLog::Line{line, status == Ce140fDrive::kIoError});
      }) {}

std::vector<DriveLog::Line> Pc1403Machine::LogFace::take() {
    std::vector<Line> out;
    if (m->drive_) out.swap(m->drive_->lines);
    return out;
}

void Pc1403Machine::setFolder(const std::string& f) {
    if (!host_) return;
    host_->folder = f;
    assignVolumes(true);
}

void Pc1403Machine::assignVolumes(bool folderChanged) {
    if (!drive_) return;
    const std::array<Volume, 2> want =
        ce140f_ ? std::array<Volume, 2>{Volume::FloppyX, host_ ? Volume::Folder : Volume::FloppyY}
        : host_ ? std::array<Volume, 2>{Volume::Folder, Volume::None}
                : std::array<Volume, 2>{Volume::None, Volume::None};
    for (int letter : {Ce140fDrive::kX, Ce140fDrive::kY}) {
        const std::size_t l = static_cast<std::size_t>(letter);
        if (want[l] == volumes_[l] && !(folderChanged && want[l] == Volume::Folder)) continue;
        volumes_[l] = want[l];
        switch (want[l]) {
        case Volume::None: drive_->drive.insert(letter, nullptr); break;
        case Volume::FloppyX:
        case Volume::FloppyY:
            drive_->drive.insert(letter,
                                 std::make_unique<FloppySideVolume>(ce140f_->disks[l], letter == Ce140fDrive::kX ? "X:" : "Y:"),
                                 kCe140f);
            break;
        case Volume::Folder:
            drive_->drive.insert(letter,
                                 host_->folder.empty()
                                     ? nullptr
                                     : std::make_unique<HostFolderVolume>(calcu::files::toPath(host_->folder)),
                                 "Host drive");
            break;
        }
    }
}

// A CE-140F drive as its media place sees it: a disk in or out (first the
// drive writes its open files onto the disk in), its side, its lamp. While
// the host drive holds Y:, the Y: disk is not reached; the lamp is the
// letter's, so it lights for the folder then.
calcu::media::DiskPlace::Drive Pc1403Machine::diskDrive(int letter) {
    calcu::media::DiskPlace::Drive d;
    Ce140fUnit* u = ce140f_.get();
    FloppyDrive* disk = &u->disks[static_cast<std::size_t>(letter)];
    const auto reached = [this, letter] {
        return drive_ && volumes_[static_cast<std::size_t>(letter)] != Volume::Folder;
    };
    d.attached = [] { return true; };
    d.hasDisk = [disk] { return disk->hasDisk(); };
    d.activity = [this, letter] { return drive_ ? drive_->drive.uses(letter) : 0; };
    d.beforeChange = [this, letter, reached] {
        if (reached()) drive_->drive.mediumChanging(letter);
    };
    d.refusesDisk = [reached]() -> std::optional<std::string> {
        if (reached()) return std::nullopt;
        return std::string(kYIsTheHostDrive);
    };
    d.load = [disk](const std::uint8_t* p, std::size_t n) {
        disk->image.assign(p, p + n);
        ++disk->revision;
        return true;
    };
    d.eject = [disk] {
        disk->image.clear();
        ++disk->revision;
    };
    d.image = [disk] { return disk->image; };
    d.revision = [disk] { return disk->revision; };
    d.side = [disk] { return disk->side; };
    d.setSide = [disk](int side) { disk->side = side == 1 ? 1 : 0; };
    return d;
}

Port11Plugs Pc1403Machine::port11Plugs() const {
    Port11Plugs p;
    p.printer = printer_ != nullptr;
    if (host_) {
        p.hostDrive = true;
        p.folder = host_->folder;
    }
    if (ce140f_) {
        p.ce140f = true;
        for (std::size_t d = 0; d < p.disks.size(); ++d) p.disks[d] = {ce140f_->disks[d].hasDisk(), ce140f_->disks[d].side};
    }
    return p;
}

Plugged Pc1403Machine::plugged() const {
    Plugged p;
    std::vector<PlugEntry> port;
    const auto add = [&](const PlugEntry& e) {
        p.byPlace.push_back(e);
        port.push_back(e);
    };
    if (ce140f_) add(ce140f_->entry);
    if (host_) add(host_->entry);
    if (printerEntry_) add(*printerEntry_);
    if (!port.empty()) p.byConnector.push_back(ConnectorPlugs{PlacePath{}, ConnectorId{kPort11}, std::move(port)});
    return p;
}

void Pc1403Machine::rebuildCaps() {
    driveCaps_.clear();
    const auto add = [&](const PlugEntry& e, KindId kind, std::string id, Capability* target) {
        driveCaps_.push_back(
            Cap{CapabilityEntry{kind, CapabilityId{std::move(id)}, PeripheralOwner{e.peripheral, e.place}}, target});
    };
    const auto at = [](const PlugEntry& e) { return e.place.steps.front().value + "/"; };
    if (ce140f_)
        for (const auto& place : ce140f_->places)
            add(ce140f_->entry, calcu::media::MediaPlace::kKind,
                at(ce140f_->entry) + std::string(calcu::media::MediaPlace::kKind.value) + "/" + place->id().value,
                place.get());
    if (host_) add(host_->entry, calcu::media::HostDriveFolder::kKind, kHostDriveFolderId.value, &folderFace_);
    // One log for the one drive on the wire: under the CE-140F while it is in.
    if (const PlugEntry* e = ce140f_ ? &ce140f_->entry : host_ ? &host_->entry : nullptr)
        add(*e, DriveLog::kKind, at(*e) + std::string(DriveLog::kKind.value), &logFace_);
}

void Pc1403Machine::plug(PeripheralRequest req, const PeripheralDescriptor&, TickRate) {
    if (req.peripheral.value == kCe126p) {
        if (printer_) board_.unplugPort11(printer_.get());
        printer_ = std::make_unique<Ce126p>(Board1403::kCyclesPerSecond);
        cassette_ = std::make_unique<calcu::media::CassettePlace>(printer_->deck(), [this] { return tapeAwaited(); });
        printerEntry_ = PlugEntry{req.place, req.peripheral, req.variant};
        board_.plugPort11(printer_.get());
        return;
    }
    const bool host = req.peripheral.value == calcu::media::kHostDrive;
    if (!host && req.peripheral.value != kCe140f) return;
    if (!drive_) {
        drive_ = std::make_unique<DriveUnit>();
        board_.plugPort11(&drive_->drive.wire());
    }
    const PlugEntry entry{req.place, req.peripheral, req.variant};
    if (host) {
        const auto* content = dynamic_cast<const calcu::media::HostDriveRequest*>(req.content.get());
        host_ = std::make_unique<HostUnit>(HostUnit{entry, content ? content->folder : std::string()});
    } else {
        ce140f_ = std::make_unique<Ce140fUnit>();
        ce140f_->entry = entry;
        for (int letter : {Ce140fDrive::kX, Ce140fDrive::kY})
            ce140f_->places.push_back(std::make_unique<calcu::media::DiskPlace>(
                MediaPlaceId{letter == Ce140fDrive::kX ? kFloppyX : kFloppyY}, kCe140f, diskDrive(letter)));
    }
    assignVolumes(host);
    rebuildCaps();
}

void Pc1403Machine::unplug(const PlacePath&, const PeripheralId& id) {
    if (printer_ && printerEntry_ && printerEntry_->peripheral == id) {
        board_.unplugPort11(printer_.get());
        cassette_.reset();
        printer_.reset();
        printerEntry_.reset();
        return;
    }
    std::unique_ptr<Ce140fUnit> goneDisks;   // kept until its volumes are off the drive (open files written out)
    if (ce140f_ && ce140f_->entry.peripheral == id) goneDisks = std::move(ce140f_);
    else if (host_ && host_->entry.peripheral == id) host_.reset();
    else return;
    assignVolumes();
    if (!ce140f_ && !host_) {
        board_.unplugPort11(&drive_->drive.wire());
        drive_.reset();
        volumes_ = {Volume::None, Volume::None};
    }
    rebuildCaps();
}

ProgramMemory::Write Pc1403Machine::Memory::write(std::uint16_t a, const std::uint8_t* data, std::size_t size) {
    if (a < start_ || a + size > 0x10000) return Write{false, a < start_ ? a : 0x10000u};
    for (std::size_t i = 0; i < size; ++i) board_.write(static_cast<std::uint16_t>(a + i), data[i]);
    return Write{true, 0};
}

// OFF closes the IA7-IA8 contact, which the ROM reads in its key wait and
// then powers down (PC-1403-Ref PC-140x/PC-140x-Keyboard.md, Key wait). The
// Ref does not say how the machine wakes when the switch goes back to ON:
// modelled as the wake of the ON key (BRK), the CPU starting again at 0000
// with the RAM kept.
void Pc1403Machine::powerSwitch(bool on) {
    board_.keyboard().setPowerSwitchOff(!on);
    if (on && board_.cpu().off()) board_.cpu().powerOn();
}

// The RESET button alone leads to MEMORY ALL CLEAR O.K.?: the cold start
// finds the A5 marker of an orderly power-off missing and keeps the RAM
// only when its one keyboard scan finds a key held (PC-1403-Ref
// PC-140x/PC-140x-Keyboard.md, Reset button; ROM bank 0A 4104). So a reset
// holds C·CE until that scan returns.
void Pc1403Machine::reset() {
    board_.reset();
    board_.keyboard().press(kResetKey, true);
    resetKeyHeld_ = true;
    scanned_ = false;
}

void Pc1403Machine::coldBoot() {
    releaseResetKey();
    board_.coldStart();
    scanned_ = false;
}

void Pc1403Machine::releaseResetKey() {
    if (!resetKeyHeld_) return;
    board_.keyboard().press(kResetKey, false);
    resetKeyHeld_ = false;
}

bool Pc1403Machine::isKeyReady() const {
    const Sc61860& cpu = board_.cpu();
    if (cpu.off()) return false;
    if (cpu.halted()) return true;
    return scanned_ && tickCount() - lastScan_ < kScanWindow;
}

std::vector<std::string> Pc1403Machine::busyWith() const {
    if (board_.buzzer().toneOn()) return {"the buzzer"};
    return {};
}

bool Pc1403Machine::tapeAwaited() const {
    if (!printer_ || board_.buzzer().code() < 6) return false;   // 11x: Xin on
    const calcu::peripherals::TapeDeck& deck = printer_->deck();
    const calcu::peripherals::TapeDeck::Status st = deck.status();
    return st.motor && (st.mode != calcu::peripherals::TapeDeck::Mode::Play || deck.atEnd());
}

int Pc1403Machine::runOne() {
    Sc61860& cpu = board_.cpu();
    if (cpu.off()) {
        if (board_.keyboard().brk()) cpu.powerOn();   // ON starts the CPU again; the RAM stays
        board_.elapse(kOffStep);
        return kOffStep;
    }
    if (cpu.pc() == kKeyScan && !cpu.halted()) {
        scanned_ = true;
        lastScan_ = tickCount();
    }
    const bool scanEnds = resetKeyHeld_ && cpu.pc() == kKeyScanReturn && !cpu.halted();
    const int n = cpu.step();
    board_.elapse(n);
    if (scanEnds) releaseResetKey();
    return n;
}

Sc61860Machine::Registers Pc1403Machine::registers() const {
    const Sc61860& c = board_.cpu();
    auto pair = [&](std::uint8_t lo) { return static_cast<std::uint16_t>(c.ram(lo) | (c.ram(lo + 1) << 8)); };
    return Registers{c.pc(), c.dp(), pair(Sc61860::kXL), pair(Sc61860::kYL),
                     c.ram(Sc61860::kA), c.ram(Sc61860::kB), c.ram(Sc61860::kI), c.ram(Sc61860::kJ),
                     c.p(), c.q(), c.r(), board_.bankLatch(), c.carry(), c.zero()};
}

void Pc1403Machine::codeAt(std::uint16_t pc, std::uint8_t out[3]) const {
    // Reading the bus has no side effects on this board (ROM, RAM, display, latches).
    auto& b = const_cast<Board1403&>(board_);
    for (int i = 0; i < 3; ++i) {
        const std::uint16_t a = static_cast<std::uint16_t>(pc + i);
        out[i] = a < Sc61860::kRomSize ? b.cpu().rom(a) : b.read(a);
    }
}

bool Pc1403Machine::boardKey(const std::string& name, bool down) {
    return board_.keyboard().press(name, down);
}

} // namespace c1403
