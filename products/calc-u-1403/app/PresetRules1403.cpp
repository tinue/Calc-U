#include "PresetRules1403.hpp"

#include "AttachKeys1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/RamCard.hpp"
#include "Product1403.hpp"
#include "debugger/DebugBlock.hpp"
#include "presets/Expect.hpp"
#include "presets/IdleWatch.hpp"
#include "presets/Reader.hpp"

namespace c1403 {

using calcu::presets::Applies;

calcu::presets::IdleRule ModelRules1403::idle() const {
    // The Sharp models' stretch (Calc-U-1600): well beyond the key-scan
    // window of isKeyReady, so a ROM between two scans is not taken as busy.
    calcu::presets::IdleRule r;
    r.stretch = calcu::machine::Seconds(20.0 / 60.0);
    r.sample = model_->cyclesPerSecond / 60;
    return r;
}

calcu::sessions::Task<calcu::presets::ItemResult> ModelRules1403::afterBuild(calcu::presets::RunContext& run) {
    // Board B's ROM stops at MEMORY ALL CLEAR O.K.? after a cold start; the
    // PC-1401's sets the BASIC pointers and goes on.
    if (model_->board == Model1403::Board::B) co_return calcu::presets::ItemResult{};
    calcu::presets::IdleWatch watch(idle());
    const std::optional<calcu::machine::Ticks> limit = static_cast<calcu::machine::Ticks>(model_->cyclesPerSecond) * 12;
    const calcu::presets::IdleOutcome w = co_await watch.wait(run.op(), limit);
    if (w.paused) co_return calcu::presets::ItemResult{false, "The machine is paused.", {}};
    co_return calcu::presets::ItemResult{};
}

std::optional<std::vector<std::uint8_t>> ModelRules1403::screenshot(calcu::machine::Machine&,
                                                                    const calcu::machine::DisplayOutput&) {
    return std::nullopt;
}

calcu::presets::ExpectReading ModelRules1403::compare(calcu::machine::Machine& m, const calcu::machine::DisplayOutput& o,
                                                      const calcu::presets::ExpectText& e) {
    calcu::presets::ExpectReading r;
    const std::optional<calcu::harness::DisplayText> t = readDisplay(o, *font_, m.descriptor());
    if (!t || !t->on) {
        r.displayOff = true;
        r.shows = "nothing (the display is off)";
        return r;
    }
    std::string all;
    for (const std::string& row : t->rows) {
        all += (all.empty() ? "" : "\n") + row;
        r.shows += (r.shows.empty() ? "" : " | ") + row;
    }
    r.found = calcu::presets::foundInLines(all, e);
    return r;
}

PresetRules1403::PresetRules1403(const DisplayFont1403& font) {
    for (const Model1403& m : models()) rules_.emplace_back(font, m);
}

calcu::presets::ModelRules& PresetRules1403::forModel(const calcu::machine::ModelId& id) {
    for (std::size_t i = 0; i < models().size(); ++i)
        if (id.value == models()[i].id) return rules_[i];
    return rules_.front();
}

std::string_view PresetRules1403::productName() const { return kProductName; }

void PresetRules1403::addKeywords(calcu::presets::Vocabulary& v) { v.add(calcu::debugger::debugBlockKey(attachKeys1403())); }

calcu::presets::SourcePlaces ModelRules1403::placesFor(const calcu::presets::SourceModules& m,
                                                       const calcu::machine::Catalogue& c) const {
    using calcu::machine::PlaceName;
    using calcu::presets::SourceModules;
    using calcu::presets::SourceSlot;
    static const std::vector<SourceSlot> kCardSlots{{&SourceModules::mem1, PlaceName{kSlot1}},
                                                    {&SourceModules::mem2, PlaceName{kSlot2}}};
    const auto card = [](const calcu::machine::Catalogue& cat, std::string_view name) -> const calcu::machine::PeripheralDescriptor* {
        for (const std::size_t size : kRamCardSizes)
            if (name == ramCardSourceName(size)) return cat.peripheral(calcu::machine::PeripheralId{ramCardPeripheral(size)});
        return nullptr;
    };
    calcu::presets::SourceSlots slots{kProductName, calcu::machine::ModelId{model_->id}, {}, card};
    if (model_->board == Model1403::Board::Pc1360) slots.takes = kCardSlots;
    return calcu::presets::placesOfSource(m, slots, c);
}

Applies ModelRules1403::applies(std::string_view k) const {
    // As on the other Sharp models: the debugger's steps are undefined, the
    // TI's debug panel is not for this model.
    if (k == "pause" || k == "pause-on-start" || k == "step" || k == "resume") return Applies::Undefined;
    if (k == "debug-panel") return Applies::NotForThisModel;
    return Applies::Yes;
}

} // namespace c1403
