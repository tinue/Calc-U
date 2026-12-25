#include "Machine/Pc140xMachine.hpp"

#include <algorithm>

#include "Board/Board1401.hpp"
#include "Board/Board1403.hpp"
#include "Ce140f/HostFolderVolume.hpp"
#include "Debug/Inspect/Inspector1261.hpp"
#include "Debug/Inspect/Inspector1350.hpp"
#include "Debug/Inspect/Inspector1401.hpp"
#include "Debug/Inspect/Inspector1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/RamCard.hpp"
#include "files/Files.hpp"

using namespace calcu::machine;

namespace c1403 {

namespace {

const CapabilityId kControlsId{"keyboard/controls"};
const CapabilityId kProgramMemoryId{"cpu/program-memory"};
const CapabilityId kInspectorId{"cpu/inspector"};
const CapabilityId kHostDriveFolderId{"host-drive/host-drive-folder"};
const CapabilityId kPrinterControlsId{"printer/controls"};
const CapabilityId kPrinterPaperId{"printer/paper-output"};
const CapabilityId kPrinterCassetteId{"printer/media-place/cassette-recorder"};
const CapabilityId kPrinterTapeId{"printer/tape-deck"};
// The PC-1261's mode, b0-b3: 1 RSV and 2 PRO as the IB lines the slide joins,
// 4 OFF, 8 RUN [ROM:pc1261/cpu-1261.rom@18DA].
constexpr std::uint16_t kSlideMode = 0x203C;

} // namespace

// The scan window: ready for 1/20 s after the last scan (the ROM scans
// several times a second).
Pc140xMachine::Pc140xMachine(MachineDescriptor d, std::optional<VariantId> variant, std::unique_ptr<Sc61860Board> board,
                             const Model1403& model)
    : Sc61860Machine(std::move(d), std::move(variant), model.traceModel), board_(std::move(board)), model_(model),
      cards_(board_->cardSlots()),
      scanWindow_(board_->cyclesPerSecond() / 20), offStep_(static_cast<int>(board_->cyclesPerSecond() / 500)),
      controls_(controls(*model.keys), [this](const ControlId&, bool on) { powerSwitch(on); },
                [this](const ControlId&, const std::string& position) { slideTo(position); }) {
    folderFace_.m = logFace_.m = this;
    for (int i = 0; i < 2; ++i) {
        CardSlot& c = cardSlots_[static_cast<std::size_t>(i)];
        c.board = board_.get();
        c.cards = cards_;
        c.slot = i;
    }
    if (model.inspector) {
        auto plugs = [this] { return port11Plugs(); };
        if (model.board == Model1403::Board::B)
            inspector_ = std::make_unique<Inspector1403>(static_cast<const Board1403&>(*board_), model.cpu, model.ramStart, *model.systemRam, plugs);
        else if (model.board == Model1403::Board::Pc1350)
            inspector_ = std::make_unique<Inspector1350>(static_cast<const Board1350&>(*board_), *model.systemRam, plugs);
        else if (model.board == Model1403::Board::Pc1261)
            inspector_ = std::make_unique<Inspector1261>(static_cast<const Board1261&>(*board_), *model.systemRam, plugs);
        else
            inspector_ = std::make_unique<Inspector1401>(static_cast<const Board1401&>(*board_), model.cpu, model.ramStart, *model.systemRam,
                                                         model.id == std::string(kPc1421), plugs);
    }
    board_->keyboard().setJumper(!model.exportModel);
    board_->coldStart();
    if (cards_) switchedOn();   // its cards come with it
    // A new machine is switched on.
    controls_.restore({SwitchPosition{ControlId{kPowerSwitch}, true}});
    slideMoved();
}

std::vector<ControlDescriptor> Pc140xMachine::controls(const Sc61860Keyboard::Matrix& keys) {
    std::vector<ControlDescriptor> out{ControlDescriptor{ControlId{kPowerSwitch}, ControlForm::Switch, "POWER"}};
    if (keys.positions.empty()) return out;
    ControlDescriptor slide{ControlId{kSlideSwitch}, ControlForm::Slide, "POWER and mode", "", {Sc61860Keyboard::kSlideOff}};
    for (const auto& p : keys.positions) slide.positions.emplace_back(p.name);
    out.push_back(std::move(slide));
    return out;
}

std::vector<CapabilityEntry> Pc140xMachine::capabilities() const {
    std::vector<CapabilityEntry> out = Sc61860Machine::capabilities();
    out.push_back(CapabilityEntry{calcu::peripherals::Controls::kKind, kControlsId, ComponentOwner{ComponentId{"keyboard"}}});
    out.push_back(CapabilityEntry{ProgramMemory::kKind, kProgramMemoryId, ComponentOwner{ComponentId{"cpu"}}});
    if (inspector_)
        out.push_back(CapabilityEntry{calcu::debugger::InspectorViews::kKind, kInspectorId, ComponentOwner{ComponentId{"cpu"}}});
    for (const auto& c : driveCaps_) out.push_back(c.entry);
    for (const CardSlot& c : cardSlots_)
        if (c.entry)
            out.push_back(CapabilityEntry{calcu::media::ModuleMedium::kKind, c.capabilityId(),
                                          PeripheralOwner{c.entry->peripheral, c.entry->place}});
    if (printerEntry_) {
        const PeripheralOwner owner{printerEntry_->peripheral, printerEntry_->place};
        out.push_back(CapabilityEntry{calcu::peripherals::Controls::kKind, kPrinterControlsId, owner});
        out.push_back(CapabilityEntry{calcu::paper::PaperOutput::kKind, kPrinterPaperId, owner});
        out.push_back(CapabilityEntry{calcu::media::MediaPlace::kKind, kPrinterCassetteId, owner});
        out.push_back(CapabilityEntry{calcu::peripherals::TapeDeckAccess::kKind, kPrinterTapeId, owner});
    }
    return out;
}

Capability* Pc140xMachine::capability(const CapabilityId& id) {
    if (id == kControlsId) return &controls_;
    if (id == kProgramMemoryId) return &memory_;
    if (id == kInspectorId) return inspector_.get();
    if (printer_ && id == kPrinterControlsId) return &printer_->controls();
    if (printer_ && id == kPrinterPaperId) return static_cast<calcu::paper::PaperOutput*>(printer_.get());
    if (printer_ && id == kPrinterCassetteId) return cassette_.get();
    if (printer_ && id == kPrinterTapeId) return tape_.get();
    for (const auto& c : driveCaps_)
        if (c.entry.id == id) return c.target;
    for (CardSlot& c : cardSlots_)
        if (c.entry && id == c.capabilityId()) return &c;
    return Sc61860Machine::capability(id);
}

// ── The module slots ────────────────────────────────────────────────────

CapabilityId Pc140xMachine::CardSlot::capabilityId() const {
    return CapabilityId{placeText(entry->place) + "/" + std::string(kKind.value)};
}

calcu::media::Content Pc140xMachine::CardSlot::content() const {
    if (cards->card(slot).empty()) return nullptr;
    // What leaves the machine is the card as switching off leaves it: a card
    // goes in and out with the power off.
    const bool off = board->cpu().off();
    if (!copy_ || copied_ != revision() || copiedOff_ != off) {
        copy_ = std::make_shared<RamCardContent>(cards->cardSwitchedOff(slot));
        copied_ = revision();
        copiedOff_ = off;
    }
    return copy_;
}

std::optional<int> Pc140xMachine::cardSlotAt(const PlacePath& place) const {
    if (place.steps.size() != 1) return std::nullopt;
    for (int s = 0; s < model_.cardSlots; ++s)
        if (place.steps.front().value == kSlots[s]) return s;
    return std::nullopt;
}

// ── The drives on the 11-pin port ───────────────────────────────────────

Pc140xMachine::DriveUnit::DriveUnit()
    : drive([this](const std::vector<std::uint8_t>& bytes) { wire.send(bytes); },
            [this](const std::string& line, std::uint8_t status) {
                lines.push_back(DriveLog::Line{line, status == Ce140fDrive::kIoError});
            }) {}

std::vector<DriveLog::Line> Pc140xMachine::LogFace::take() {
    std::vector<Line> out;
    if (m->drive_) out.swap(m->drive_->lines);
    return out;
}

void Pc140xMachine::setFolder(const std::string& f) {
    if (!host_) return;
    host_->folder = f;
    assignVolumes(true);
}

void Pc140xMachine::assignVolumes(bool folderChanged) {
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
    countDrives();
}

void Pc140xMachine::countDrives() {
    if (!drive_) return;
    const Ce140fVolume* y = drive_->drive.volume(Ce140fDrive::kY);
    drive_->drive.setDrives(y && y->present() ? 2 : 1);
}

// A CE-140F drive as its media place sees it: a disk in or out (first the
// drive writes its open files onto the disk in), its side, its lamp. While
// the host drive holds Y:, the Y: disk is not reached; the lamp is the
// letter's, so it lights for the folder then.
calcu::media::DiskPlace::Drive Pc140xMachine::diskDrive(int letter) {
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
    d.load = [this, disk](const std::uint8_t* p, std::size_t n) {
        disk->image.assign(p, p + n);
        ++disk->revision;
        countDrives();
        return true;
    };
    d.eject = [this, disk] {
        disk->image.clear();
        ++disk->revision;
        countDrives();
    };
    d.image = [disk] { return disk->image; };
    d.revision = [disk] { return disk->revision; };
    d.side = [disk] { return disk->side; };
    d.setSide = [disk](int side) { disk->side = side == 1 ? 1 : 0; };
    return d;
}

Port11Plugs Pc140xMachine::port11Plugs() const {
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

Plugged Pc140xMachine::plugged() const {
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
    std::vector<PlugEntry> cards;
    for (const CardSlot& c : cardSlots_)
        if (c.entry) {
            p.byPlace.push_back(*c.entry);
            cards.push_back(*c.entry);
        }
    if (!cards.empty()) p.byConnector.push_back(ConnectorPlugs{PlacePath{}, ConnectorId{kModuleSlots}, std::move(cards)});
    return p;
}

void Pc140xMachine::rebuildCaps() {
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

void Pc140xMachine::plug(PeripheralRequest req, const PeripheralDescriptor& d, TickRate) {
    if (const std::optional<int> slot = cardSlotAt(req.place)) {
        // The card's bytes: the request's (a saved card), else the fresh card's.
        const auto* given = dynamic_cast<const RamCardContent*>(req.content.get());
        const auto* fresh = dynamic_cast<const RamCardContent*>(d.productData.get());
        const auto* card = given && isRamCardSize(given->bytes.size()) ? given : fresh;
        CardSlot& c = cardSlots_[static_cast<std::size_t>(*slot)];
        if (!card || !c.cards->setCard(*slot, card->bytes)) return;
        c.entry = PlugEntry{req.place, req.peripheral, req.variant};
        return;
    }
    if (req.peripheral.value == kCe126p) {
        if (printer_) board_->unplugPort11(printer_.get());
        printer_ = std::make_unique<Ce126p>(board_->cyclesPerSecond());
        cassette_ = std::make_unique<calcu::media::CassettePlace>(printer_->deck(), [this] { return awaitsMedium(); });
        tape_ = std::make_unique<calcu::peripherals::TapeDeckAccess>(printer_->deck());
        printerEntry_ = PlugEntry{req.place, req.peripheral, req.variant};
        board_->plugPort11(printer_.get());
        return;
    }
    const bool host = req.peripheral.value == calcu::media::kHostDrive;
    if (!host && req.peripheral.value != kCe140f) return;
    if (!drive_) {
        drive_ = std::make_unique<DriveUnit>();
        board_->plugPort11(&drive_->wire);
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

void Pc140xMachine::unplug(const PlacePath& place, const PeripheralId& id) {
    if (const std::optional<int> slot = cardSlotAt(place)) {
        CardSlot& c = cardSlots_[static_cast<std::size_t>(*slot)];
        if (!c.entry || c.entry->peripheral != id) return;
        c.cards->takeCard(*slot);
        c.entry.reset();
        return;
    }
    if (printer_ && printerEntry_ && printerEntry_->peripheral == id) {
        board_->unplugPort11(printer_.get());
        tape_.reset();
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
        board_->unplugPort11(&drive_->wire);
        drive_.reset();
        volumes_ = {Volume::None, Volume::None};
    }
    rebuildCaps();
}

std::uint16_t Pc140xMachine::Memory::ramStart() const {
    if (!cards_) return model_.ramStart;
    return static_cast<std::uint16_t>(std::min<std::uint32_t>(cards_->cardsStart(), 0xFFFF));
}

ProgramMemory::Write Pc140xMachine::Memory::write(std::uint16_t a, const std::uint8_t* data, std::size_t size) {
    const std::uint16_t start = ramStart();
    const std::uint32_t end = model_.ramEnd;
    if (a < start || a + size > end) return Write{false, a < start ? a : end};
    for (std::size_t i = 0; i < size; ++i)
        if (!board_.ram(static_cast<std::uint16_t>(a + i))) return Write{false, static_cast<std::uint32_t>(a + i)};
    for (std::size_t i = 0; i < size; ++i) board_.write(static_cast<std::uint16_t>(a + i), data[i]);
    return Write{true, 0};
}

// OFF closes the IA7-IA8 contact, which the ROM reads in its key wait and
// then powers down (PC-1403-Ref PC-140x/PC-140x-Keyboard.md, Key wait). The
// Ref does not say how the machine wakes when the switch goes back to ON:
// modelled as the wake of the ON key (BRK), the CPU starting again at 0000
// with the RAM kept.
void Pc140xMachine::powerSwitch(bool on) {
    board_->keyboard().setPowerSwitchOff(!on);
    if (on && board_->cpu().off()) board_->cpu().powerOn();
    slideMoved();
}

// The slide moved by its control: at OFF the POWER switch is off, at every
// other position on.
void Pc140xMachine::slideTo(const std::string& position) {
    const bool on = position != Sc61860Keyboard::kSlideOff;
    if (on) board_->keyboard().press(position, true);
    controls_.set(ControlId{kPowerSwitch}, on);
}

void Pc140xMachine::slideMoved() {
    const std::string at = board_->keyboard().slidePosition();
    controls_.moved(ControlId{kSlideSwitch}, at);
    if (at == slideAt_) return;
    slideAt_ = at;
    slidePending_ = true;
}

bool Pc140xMachine::slideTaken() const {
    const Sc61860Keyboard& keys = board_->keyboard();
    const int mode = keys.powerSwitchOff() ? 4 : keys.slideJoins() ? keys.slideJoins() : 8;
    return (board_->peek(kSlideMode) & 0x0F) == mode;
}

// The RESET button alone leads to MEMORY ALL CLEAR O.K.?: the cold start
// finds the A5 marker of an orderly power-off missing and keeps the RAM
// only when its one keyboard scan finds a key held (PC-1403-Ref
// PC-140x/PC-140x-Keyboard.md, Reset button; ROM bank 0A 4104). So a reset
// holds C·CE until that scan returns.
void Pc140xMachine::reset() {
    board_->reset();
    board_->keyboard().press(model_.resetKey, true);
    resetKeyHeld_ = true;
    scanned_ = false;
}

void Pc140xMachine::powerCycle() {
    if (cards_) switchedOn();
    else reset();
}

void Pc140xMachine::switchedOn() {
    releaseResetKey();
    board_->reset();
    board_->cpu().setRam(0x20, model_.powerOffMark);
    for (std::uint8_t a = 0x21; a < 0x28; ++a) board_->cpu().setRam(a, 0xA5);
    scanned_ = false;
}

void Pc140xMachine::coldBoot() {
    releaseResetKey();
    board_->coldStart();
    scanned_ = false;
}

void Pc140xMachine::releaseResetKey() {
    if (!resetKeyHeld_) return;
    board_->keyboard().press(model_.resetKey, false);
    resetKeyHeld_ = false;
}

bool Pc140xMachine::isKeyReady() const {
    const Sc61860& cpu = board_->cpu();
    if (cpu.off()) return false;
    // The key wait takes a moved slide for a key: one pressed before it has
    // done so is lost [ROM:pc1261/cpu-1261.rom@114C].
    if (slidePending_) return false;
    if (model_.keyHeldMask && (board_->peek(model_.keyHeldAddress) & model_.keyHeldMask)) return false;
    if (cpu.halted()) return true;
    return scanned_ && tickCount() - lastScan_ < scanWindow_;
}

std::vector<std::string> Pc140xMachine::busyWith() const {
    if (board_->buzzer().toneOn()) return {"the buzzer"};
    return {};
}

bool Pc140xMachine::awaitsMedium() const {
    if (!printer_ || board_->buzzer().code() < 6) return false;   // 11x: Xin on
    const calcu::peripherals::TapeDeck& deck = printer_->deck();
    return deck.motor() && !deck.playing();
}

int Pc140xMachine::runOne() {
    Sc61860& cpu = board_->cpu();
    if (cpu.off()) {
        if (board_->keyboard().brk()) cpu.powerOn();   // ON starts the CPU again; the RAM stays
        board_->elapse(offStep_);
        return offStep_;
    }
    if (cpu.pc() == model_.keyScan && !cpu.halted()) {
        scanned_ = true;
        lastScan_ = tickCount();
        if (slidePending_ && slideTaken()) slidePending_ = false;
    }
    const bool scanEnds = resetKeyHeld_ && cpu.pc() == model_.keyScanReturn && !cpu.halted();
    const int n = cpu.step();
    board_->elapse(n);
    if (scanEnds) releaseResetKey();
    return n;
}

Sc61860Machine::Registers Pc140xMachine::registers() const {
    const Sc61860& c = board_->cpu();
    auto pair = [&](std::uint8_t lo) { return static_cast<std::uint16_t>(c.ram(lo) | (c.ram(lo + 1) << 8)); };
    return Registers{c.pc(), c.dp(), pair(Sc61860::kXL), pair(Sc61860::kYL),
                     c.ram(Sc61860::kA), c.ram(Sc61860::kB), c.ram(Sc61860::kI), c.ram(Sc61860::kJ),
                     c.p(), c.q(), c.r(), board_->bankLatch(), c.carry(), c.zero()};
}

void Pc140xMachine::codeAt(std::uint16_t pc, std::uint8_t out[3]) const {
    for (int i = 0; i < 3; ++i) {
        const std::uint16_t a = static_cast<std::uint16_t>(pc + i);
        out[i] = a < Sc61860::kRomSize ? board_->cpu().rom(a) : board_->peek(a);
    }
}

bool Pc140xMachine::boardKey(const std::string& name, bool down) {
    // SHIFT holds for the next key: the ROM keeps it in the display's
    // symbol, and clears it once it has seen the slide move.
    if (name == Sc61860Keyboard::kMode && !model_.keys->positions.empty()) {
        if (down) board_->keyboard().modeKey(board_->lcd().symbolSet("SHIFT"));
        slideMoved();
        return true;
    }
    const bool known = board_->keyboard().press(name, down);
    slideMoved();
    return known;
}

} // namespace c1403
