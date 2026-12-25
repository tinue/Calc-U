#pragma once
// What the product's tests share: the ROM set of roms/ for every model,
// the PC-1421 too (a test that needs it is skipped without it),
// looked up once; a model built on it; a model's board on no ROMs; the
// core's key ids.
#include <cstdio>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Board/Board.hpp"
#include "Board/Sc61860Keyboard.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/Pc140xMachine.hpp"
#include "Machine/RamCard.hpp"
#include "MediaKinds1403.hpp"
#include "Product1403.hpp"
#include "TestHarness.hpp"
#include "roms/Bundle.hpp"
#include "roms/Lookup.hpp"

namespace c1403::test {

// The names of the lit indicators, a blank between them.
inline std::string litIndicators(const calcu::machine::DisplayOutput& display) {
    std::string lit;
    for (const auto& i : display.indicators)
        if (i.on) lit += (lit.empty() ? "" : " ") + i.name;
    return lit;
}

// The ROM set of these models alone, from `bundle`; a model whose files are
// all good runs.
inline calcu::roms::LookupResult lookUpRoms(const calcu::roms::Bundle& bundle,
                                            const calcu::machine::Catalogue& models = catalogue()) {
    return calcu::roms::lookUp(calcu::roms::fullSet(models), bundle, nullptr, calcu::roms::RomPolicy::PerModel);
}

inline const calcu::roms::LookupResult& roms() {
    static const calcu::roms::LookupResult r = lookUpRoms(calcu::roms::DirectoryBundle("roms"), harnessCatalogue());
    return r;
}
inline bool romsPresent() { return roms().ok(); }
inline constexpr const char* kNoRoms = "the ROMs are not in roms/ (roms/fetch_roms.sh)";

// Every model, with the bundled RAM cards, as the harness has them.
inline constexpr const char* kCardsDir = "frontends/qt6/resources/cards";
inline const calcu::machine::Catalogue& cardCatalogue() {
    static const calcu::machine::Catalogue c = [] {
        calcu::machine::Catalogue with = harnessCatalogue();
        addRamCards(with, kCardsDir);
        return with;
    }();
    return c;
}

// The largest RAM card `model` takes.
inline std::string largestCard(const std::string& model) {
    return ramCardPeripheral(ramCardFits(0x8000, modelOf(model)->cardPinOut()) ? 0x8000 : 0x4000);
}

// The model on the images of `set`, or null with the reason in `error`;
// with sound at `soundRate` samples per second (0: none). A model with card
// slots gets a fresh RAM card in slot 1, the largest it takes (32 KB, the
// PC-1350 16 KB): all but the PC-1350 show only `*` without one; `cards`:
// these from slot 1 on in its place.
inline std::unique_ptr<calcu::machine::Machine> buildMachine(const calcu::roms::LookupResult& set,
                                                             const std::string& model, std::string* error = nullptr,
                                                             int soundRate = 0,
                                                             std::optional<calcu::machine::VariantId> variant = {},
                                                             std::vector<std::string> cards = {}) {
    using namespace calcu::machine;
    BuildRequest req;
    req.model = ModelId{model};
    req.variant = variant;
    req.soundRate = soundRate;
    const MachineDescriptor* d = cardCatalogue().model(req.model);
    if (!d || !set.set) {
        if (error) *error = d ? "no ROM set" : "unknown model " + model;
        return nullptr;
    }
    req.roms = set.set->imagesFor(*d, variant);
    if (cards.empty() && modelOf(model)->cardSlots()) cards.push_back(largestCard(model));
    for (std::size_t i = 0; i < cards.size() && i < std::size(kSlots); ++i) {
        PeripheralRequest card;
        card.place = PlacePath{{PlaceName{kSlots[i]}}};
        card.peripheral = PeripheralId{cards[i]};
        req.peripherals.push_back(std::move(card));
    }
    Builder1403 builder;
    BuildResult built = build(cardCatalogue(), builder, req);
    if (!built.machine && error) *error = built.refusal;
    return std::move(built.machine);
}

// The ROMs of `model` are all there and good.
inline bool romsFor(const char* model) { return buildMachine(roms(), model) != nullptr; }

// Why a test of `model` is skipped.
inline const char* noRoms(const std::string& model) {
    static std::map<std::string, std::string> texts;
    return texts.try_emplace(model, "the " + model + "'s ROMs are not in roms/ (roms/fetch_roms.sh)").first->second.c_str();
}

// `test` on every SC61860 model whose ROMs are there; one without them is
// named, and so is one with a failed check.
template <class Test> void forEachModel(Test test) {
    for (const Model1403& m : models()) {
        if (!romsFor(m.id)) {
            testharness::skip(noRoms(m.id));
            continue;
        }
        const int failed = testharness::failCount();
        test(m);
        if (testharness::failCount() != failed) std::fprintf(stderr, "  on the %s\n", m.id);
    }
}

// Whether the ROM of `m` passes its row's .keyScan within ten seconds of a cold
// boot, looked at once per model. With a wrong address the machine never says
// that it takes keys, and every wait of a test runs for hours of its time.
inline bool scansKeys(const Model1403& m) {
    static std::map<std::string, bool> known;
    if (const auto it = known.find(m.id); it != known.end()) return it->second;
    const auto machine = buildMachine(roms(), m.id);
    bool scans = false;
    if (machine) {
        machine->coldBoot();
        const auto& cpu = static_cast<Pc140xMachine&>(*machine).board().cpu();
        const auto end = machine->tickCount() + 10 * machine->descriptor().tickRate;
        while (!(scans = cpu.pc() == m.keyScan) && machine->tickCount() < end) machine->advance(1);
    }
    if (!scans)
        std::fprintf(stderr, "  the ROM of the %s does not pass .keyScan %04X of its row (Models1403.cpp): the address every key scan passes\n",
                     m.id, static_cast<unsigned>(m.keyScan));
    return known[m.id] = scans;
}

// The clock of every model but the PC-1401 and PC-1402.
inline constexpr std::uint32_t kCyclesPerSecond = 256'000;

// The board of `model`, its ROMs not loaded.
inline Board boardOf(const char* model, int soundRate = 0) { return makeBoard(*modelOf(model), soundRate); }

// `roms`: the CPU ROM, then the BASIC ROM or the banks.
inline void loadRoms(Board& b, std::vector<std::span<const std::uint8_t>> roms) { b.loadRoms(roms); }

// `key` held for `hold`, then up for `gap`.
inline void press(calcu::machine::Machine& m, const calcu::machine::KeyId& key, calcu::machine::Ticks hold,
                  calcu::machine::Ticks gap) {
    m.keyDown(key);
    m.advance(hold);
    m.keyUp(key);
    m.advance(gap);
}

// The key names of `m`.
inline std::set<std::string> coreKeys(const Sc61860Keyboard::Matrix& m) {
    std::set<std::string> keys;
    for (const std::string& n : Sc61860Keyboard::names(m)) keys.insert(n);
    return keys;
}

} // namespace c1403::test
