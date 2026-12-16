#include "Machine/Catalogue1403.hpp"

#include "Ce126p/Ce126p.hpp"
#include "Machine/Pc140xMachine.hpp"
#include "Machine/RamCard.hpp"
#include "media/Cassette.hpp"
#include "media/Floppy.hpp"
#include "media/HostDriveFolder.hpp"

using namespace calcu::machine;

namespace c1403 {

namespace {

// A model's descriptor: the buzzer, the key matrix with its POWER switch
// (the PC-1360 has an OFF key instead), the SC61860 to debug, and the 11-pin
// port. The printer fits every board's port and comes first, so the bar's
// pickers keep their places across the models; the drives need IO1 and IO2,
// which board B and the PC-1360's have and the PC-1401's lacks. The
// PC-1360's two module slots come after the port's places, so those keep
// their places on every model.
MachineDescriptor descriptorOf(const Model1403& m) {
    MachineDescriptor d;
    d.model = ModelId{m.id};
    d.tickRate = m.cyclesPerSecond;
    d.display = Sc61860Lcd::descriptor(*m.panel);
    d.hasSound = true;   // the buzzer (Board/Sc61860Buzzer)
    for (const std::string& name : Sc61860Keyboard::names(*m.keys)) d.keys.push_back(KeyDescriptor{KeyId{name}, {}});
    d.controls = Pc140xMachine::controls(m);
    d.components = {ComponentDescriptor{ComponentId{"cpu"}, m.cpu, Depth::Separate, std::nullopt},
                    ComponentDescriptor{ComponentId{"keyboard"},
                                        d.controls.empty() ? "key matrix" : "key matrix and POWER switch",
                                        Depth::Functional, std::nullopt}};
    d.debugTargets = {DebugTargetId{"SC61860"}};   // Debug/Sc61860Debugging
    d.roms = *m.roms;
    const auto pinOut = [](const char* id) {
        return PinOutDescriptor{PinOutId{id}, PinOutLevel::Functional, Takes::Chain, AfterChange::Nothing};
    };
    const auto place = [](const char* name, const char* pinOutId) {
        return PlaceDescriptor{PlaceName{name}, ConnectorId{kPort11}, PinOutId{pinOutId}, 1};
    };
    ConnectorDescriptor port{ConnectorId{kPort11}, "11-pin port", {}};
    d.places = {place(kPrinterPlace, kPort11PrinterPinOut)};
    if (m.board != Model1403::Board::Pc1401) {
        port.pinOuts = {pinOut(kPort11PinOut), pinOut(kPort11HostDrivePinOut)};
        d.places.push_back(place(kDiskDrivePlace, kPort11PinOut));
        d.places.push_back(place(calcu::media::kHostDrivePlace, kPort11HostDrivePinOut));
    }
    port.pinOuts.push_back(pinOut(kPort11PrinterPinOut));
    d.connectors = {std::move(port)};
    if (m.board == Model1403::Board::Pc1360) {
        // A card goes in with the power off: the ROM sets the cards up when
        // the machine starts [ROM:pc1360/B3-1360.rom@41B3].
        d.connectors.push_back(ConnectorDescriptor{
            ConnectorId{kModuleSlots}, "module slots",
            {PinOutDescriptor{PinOutId{kRamCardPinOut}, PinOutLevel::Functional, Takes::Chain, AfterChange::PowerCycle}}});
        for (const char* slot : {kSlot1, kSlot2})
            d.places.push_back(PlaceDescriptor{PlaceName{slot}, ConnectorId{kModuleSlots}, PinOutId{kRamCardPinOut}, 1});
    }
    return d;
}

const RomImage* imageOf(const BuildRequest& req, const std::string& name) {
    for (const RomImage& i : req.roms)
        if (i.fileName == name) return &i;
    return nullptr;
}

std::vector<PeripheralDescriptor> peripherals() {
    PeripheralDescriptor hostDrive;
    hostDrive.id = PeripheralId{calcu::media::kHostDrive};
    hostDrive.name = "host drive";
    hostDrive.fits = {PinOutId{kPort11HostDrivePinOut}};
    PeripheralDescriptor ce140f;
    ce140f.id = PeripheralId{kCe140f};
    ce140f.name = kCe140f;
    ce140f.fits = {PinOutId{kPort11PinOut}};
    ce140f.mediaPlaces = {
        MediaPlaceDescriptor{MediaPlaceId{kFloppyX}, calcu::media::kFloppyKind, MediaPassage::Holding, {0, 1}},
        MediaPlaceDescriptor{MediaPlaceId{kFloppyY}, calcu::media::kFloppyKind, MediaPassage::Holding, {0, 1}}};
    ce140f.components = {ComponentDescriptor{ComponentId{"drive"}, "CE-140F pocket disk drive", Depth::Functional,
                                             std::nullopt}};
    // The CE-126P: the FEED key; its paper the capability printer/paper-output
    // while it is plugged in; its cassette recorder.
    PeripheralDescriptor ce126p;
    ce126p.id = PeripheralId{kCe126p};
    ce126p.name = kCe126p;
    ce126p.fits = {PinOutId{kPort11PrinterPinOut}};
    ce126p.controls = Ce126p::controlDescriptors();
    ce126p.mediaPlaces = {MediaPlaceDescriptor{MediaPlaceId{calcu::media::kCassettePlace}, calcu::media::kCassetteKind,
                                               MediaPassage::Holding, {}}};
    ce126p.components = {ComponentDescriptor{ComponentId{"printer"}, "CE-126P printer", Depth::Functional, std::nullopt}};
    std::vector<PeripheralDescriptor> out{ce140f, hostDrive, ce126p};
    // The fresh RAM cards, one per size: all zeros. What a new card's RAM
    // holds is not known; the ROM asks to clear a card it finds unformatted.
    for (std::size_t size : kRamCardSizes) {
        PeripheralDescriptor card;
        card.id = PeripheralId{ramCardPeripheral(size)};
        card.name = ramCardName(size);
        card.fits = {PinOutId{kRamCardPinOut}};
        card.components = {ComponentDescriptor{ComponentId{"ram"}, card.name, Depth::Functional, std::nullopt}};
        card.productData = std::make_shared<RamCardContent>(std::vector<std::uint8_t>(size, 0));
        out.push_back(std::move(card));
    }
    return out;
}

Catalogue catalogueOf(bool guiOnly) {
    std::vector<MachineDescriptor> models;
    for (const Model1403& m : c1403::models())
        if (m.gui || !guiOnly) models.push_back(descriptorOf(m));
    return Catalogue(std::move(models), peripherals());
}

} // namespace

const Catalogue& catalogue() {
    static const Catalogue c = catalogueOf(true);
    return c;
}

const Catalogue& harnessCatalogue() {
    static const Catalogue c = catalogueOf(false);
    return c;
}

std::vector<PeripheralRequest> builtInPeripherals(const std::string& model) {
    const Model1403* m = modelOf(model);
    if (!m || m->board != Model1403::Board::Pc1360) return {};
    PeripheralRequest card;
    card.place = PlacePath{{PlaceName{kSlot1}}};
    card.peripheral = PeripheralId{ramCardPeripheral(0x8000)};
    return {card};
}

BuildResult Builder1403::build(const BuildRequest& req, const Catalogue& cat) {
    BuildResult r;
    const MachineDescriptor* d = cat.model(req.model);
    const Model1403* model = modelOf(req.model.value);
    if (!d || !model) {
        r.refusal = "Unknown model " + req.model.value + ".";
        return r;
    }
    std::vector<std::span<const std::uint8_t>> images;
    for (const RomEntry& entry : d->romsFor(req.variant)) {
        if (const RomImage* image = imageOf(req, entry.fileName)) images.emplace_back(image->bytes);
        else r.missingRoms.push_back(entry.fileName);
    }
    if (!r.missingRoms.empty()) return r;
    auto machine = std::make_unique<Pc140xMachine>(*d, buildBoard(*model, images, req.soundRate), *model);
    // The peripherals of the request (a preset's), plugged in at the build:
    // the build is the start, so nothing follows.
    for (const PeripheralRequest& p : req.peripherals)
        if (const ChangeResult c = machine->attach(p, cat); c.refused) {
            r.refusal = c.refused->reason;
            r.missingRoms = c.refused->missingRoms;
            return r;
        }
    r.machine = std::move(machine);
    return r;
}

} // namespace c1403
