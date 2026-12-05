#include "PresetRules1403.hpp"

#include "Board1403/Board1401.hpp"
#include "Board1403/Board1403.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Product1403.hpp"
#include "presets/Expect.hpp"

namespace c1403 {

using calcu::presets::Applies;

calcu::presets::IdleRule ModelRules1403::idle() const {
    // The Sharp models' stretch (Calc-U-1600): well beyond the key-scan
    // window of isKeyReady, so a ROM between two scans is not taken as busy.
    calcu::presets::IdleRule r;
    r.stretch = calcu::machine::Seconds(20.0 / 60.0);
    r.sample = rate_ / 60;
    return r;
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

PresetRules1403::PresetRules1403(const calcu::harness::GlyphFont& font)
    : rules_(font, Board1403::kCyclesPerSecond), rules1401_(font, Board1401::kCyclesPerSecond) {}

calcu::presets::ModelRules& PresetRules1403::forModel(const calcu::machine::ModelId& m) {
    return m.value == kPc1401 || m.value == kPc1402 ? rules1401_ : rules_;
}

std::string_view PresetRules1403::productName() const { return kProductName; }

Applies ModelRules1403::applies(std::string_view k) const {
    // As on the other Sharp models: the debugger's steps are undefined, the
    // TI's debug panel is not for this model.
    if (k == "pause" || k == "pause-on-start" || k == "step" || k == "resume") return Applies::Undefined;
    if (k == "debug-panel") return Applies::NotForThisModel;
    return Applies::Yes;
}

} // namespace c1403
