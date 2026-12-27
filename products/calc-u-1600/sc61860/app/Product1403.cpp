#include "Product1403.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "Board/Sc61860Keyboard.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/RamCard.hpp"
#include "Machine/TraceRecords.hpp"
#include "roms/FullSet.hpp"
#include "typing/TypingEngine.hpp"

namespace c1403 {

using namespace calcu::machine;

namespace {

// The glyphs of `source` from its ROM image, whole within it.
void addGlyphs(calcu::harness::GlyphFont& f, const GlyphSource& source, const std::vector<std::uint8_t>& image) {
    for (const GlyphRun& run : source.runs)
        for (int n = 0; n < run.count; ++n) {
            calcu::harness::Glyph g;
            g.text = calcu::typing::encodeUtf8(run.first + static_cast<char32_t>(n));
            const std::size_t at = static_cast<std::size_t>(run.address - source.base + 5 * n);
            if (at + 5 > image.size()) continue;
            for (std::size_t c = 0; c < 5; ++c) g.columns[c] = image[at + (source.mirrored ? 4 - c : c)];
            f.glyphs.push_back(std::move(g));
        }
}

// The machine's trace records into the library's trace file.
class Recorder1403 final : public calcu::debugger::TraceRecorder {
public:
    Recorder1403(TraceRecords& r, std::string buttonFile) : records_(&r), buttonFile_(std::move(buttonFile)) {}
    void begin(std::vector<std::uint8_t>& out) override {
        if (records_) records_->begin(out);
    }
    bool take(std::vector<std::uint8_t>& out, std::uint64_t budget) override {
        return !records_ || records_->take(out, budget);
    }
    std::uint64_t endBytes() const override { return calcu::debugger::kTraceSessionEndBytes; }
    void end(std::vector<std::uint8_t>& out) override {
        if (records_) records_->end(out);
    }
    std::string buttonFileName() const override { return buttonFile_; }
    void machineGone() override { records_ = nullptr; }

private:
    TraceRecords* records_;
    std::string buttonFile_;
};

} // namespace

std::unique_ptr<calcu::debugger::TraceRecorder> makeTraceRecorder1403(Machine& m, std::string buttonFile) {
    TraceRecords* r = first<TraceRecords>(m);
    return r ? std::make_unique<Recorder1403>(*r, std::move(buttonFile)) : nullptr;
}

DisplayFont1403 displayFont(const calcu::roms::RomSet* set) {
    DisplayFont1403 out;
    for (const Model1403& m : models()) {
        const FontSpec* spec = m.font;
        if (std::any_of(out.fonts.begin(), out.fonts.end(), [&](const auto& f) { return f.first == spec; })) continue;
        calcu::harness::GlyphFont& f = out.fonts.emplace_back(spec, calcu::harness::GlyphFont{}).second;
        f.cellWidth = spec->cellWidth;
        f.cellHeight = spec->cellHeight;
        f.left = spec->left;
        for (const GlyphSource& source : spec->sources)
            if (const std::vector<std::uint8_t>* image = set ? set->bytes(source.file) : nullptr) {
                addGlyphs(f, source, *image);
                break;
            }
    }
    return out;
}

std::optional<calcu::harness::DisplayText> readDisplay(const DisplayOutput& o, const DisplayFont1403& font,
                                                       const MachineDescriptor& d) {
    const auto* f = std::get_if<DotMatrixFrame>(&o.frame);
    if (!f) return std::nullopt;
    calcu::harness::DisplayText t =
        calcu::harness::readDotMatrix(*f, font.of(d.model), o.indicators, d.display.indicators);
    t.on = o.on;
    return t;
}

MachineBuilder& Machines1403::builder() {
    static Builder1403 b;
    return b;
}

// Text is typed as the keys print it: digits, letters (upper case is the
// PC-1403's default, the PC-1401 has no other), space, the operators and √
// on their own keys, and the characters of the shifted key table (PC-1403
// bank 08 42EC, PC-1401 826E: the same keys) as SHIFT then the key, π as
// SHIFT EXP; SHIFT holds for the next key, as on the machine. The PC-1421
// has ( and ) on RM and M+ and no π [ROM:pc1421/bas-1421.rom@8246]. The
// PC-1360 and the PC-1350 have : and ; on keys of their own and their shifted characters
// elsewhere: @ on P, √ on O, π on I, ^ on -, < on ( and > on )
// [ROM:pc1360/B0-1360.rom@4708] [ROM:pc1350/bas-1350.rom@8485]. The PC-1261 has no comma, colon, semicolon
// or bracket keys: they and its other signs are shifted
// [ROM:pc1261/bas-1261.rom@840C].
namespace {

calcu::typing::TypingProfile typingProfile(const Model1403& m) {
    const TickRate rate = m.cyclesPerSecond;
    const std::span<const CharKey> own = m.charKeys;
    calcu::typing::TypingProfile p;
    p.minHold = calcu::typing::ticksOf(0.060, rate);
    p.typed = calcu::typing::Cadence{calcu::typing::ticksOf(0.060, rate), calcu::typing::ticksOf(0.060, rate)};
    p.queuedWaitsForReadiness = true;
    p.readinessPoll = calcu::typing::ticksOf(0.005, rate);
    // BRK is outside the matrix (TEST 08) and the ROM tests it while a program
    // runs, outside its key wait: it waits for key readiness only briefly. So
    // does a slide switch, the PC-1261's [ROM:pc1261/bas-1261.rom@B2C8].
    const auto outsideMatrix = [positions = m.keys->positions](const KeyId& k) {
        if (k.value == Sc61860Keyboard::kBrk) return true;
        for (const Sc61860Keyboard::Position& s : positions)
            if (k.value == s.name) return true;
        return false;
    };
    p.doesNotWait = outsideMatrix;
    p.doesNotWaitAfter = calcu::typing::ticksOf(0.2, rate);
    p.shiftedKey = [outsideMatrix](const KeyId& k) -> std::vector<calcu::typing::Press> {
        using calcu::typing::Press;
        if (k.value == "shift" || k.value == "lock" || outsideMatrix(k)) return {};
        return {Press{KeyId{"shift"}}, Press{k}};
    };
    p.charKeys = [own](char32_t c, const calcu::typing::TypingSupport*)
        -> std::optional<std::vector<calcu::typing::Press>> {
        using calcu::typing::Press;
        const auto typed = [](std::string key, bool shift) {
            if (shift) return std::vector<Press>{Press{KeyId{"shift"}}, Press{KeyId{std::move(key)}}};
            return std::vector<Press>{Press{KeyId{std::move(key)}}};
        };
        for (const CharKey& k : own)
            if (k.c == c) return k.key ? std::optional(typed(k.key, k.shift)) : std::nullopt;
        std::string key;
        bool shift = false;
        if (c >= U'0' && c <= U'9') key = std::string(1, static_cast<char>(c));
        else if (c >= U'a' && c <= U'z') key = std::string(1, static_cast<char>(c));
        else if (c >= U'A' && c <= U'Z') key = std::string(1, static_cast<char>(c - U'A' + U'a'));
        else {
            switch (c) {
            case U' ': key = "spc"; break;
            case U'+': key = "plus"; break;
            case U'-': key = "minus"; break;
            case U'*': key = "mul"; break;
            case U'/': key = "div"; break;
            case U'=': key = "eq"; break;
            case U'.': key = "dot"; break;
            case U',': key = "comma"; break;
            case U'(': key = "lpar"; break;
            case U')': key = "rpar"; break;
            case U'^': key = "pow"; break;
            case U'√': key = "sqrt"; break;
            case U'π': key = "exp"; shift = true; break;
            case U'!': key = "q"; shift = true; break;
            case U'"': key = "w"; shift = true; break;
            case U'#': key = "e"; shift = true; break;
            case U'$': key = "r"; shift = true; break;
            case U'%': key = "t"; shift = true; break;
            case U'&': key = "y"; shift = true; break;
            case U'?': key = "u"; shift = true; break;
            case U'@': key = "i"; shift = true; break;
            case U':': key = "o"; shift = true; break;
            case U';': key = "p"; shift = true; break;
            case U'<': key = "mul"; shift = true; break;
            case U'>': key = "minus"; shift = true; break;
            default: return std::nullopt;
            }
        }
        return typed(std::move(key), shift);
    };
    p.enter = KeyId{"enter"};
    return p;
}

bool hasKey(const Model1403& m, const char* key) {
    for (const std::string& name : Sc61860Keyboard::names(*m.keys))
        if (name == key) return true;
    return false;
}

} // namespace

Typing1403::Entry::Entry(const Model1403& m)
    : model(m.id), profile(typingProfile(m)),
      map(profile, KeyboardMap1403::Keys{.mode = hasKey(m, "mode") ? "mode" : "basic",
                                         .back = hasKey(m, "bs") ? "bs" : "left",
                                         .cls = hasKey(m, "cls"),
                                         .sml = hasKey(m, "sml"),
                                         .insDel = hasKey(m, "ins") && hasKey(m, "del"),
                                         .shiftMode = !m.keys->positions.empty()}) {}

Typing1403::Typing1403() {
    for (const Model1403& m : models()) entries_.push_back(std::make_unique<Entry>(m));
}

const Typing1403::Entry* Typing1403::entry(const ModelId& m) const {
    for (const auto& e : entries_)
        if (e->model == m.value) return e.get();
    return nullptr;
}

const calcu::typing::TypingProfile* Typing1403::profile(const ModelId& m) const {
    const Entry* e = entry(m);
    return e ? &e->profile : nullptr;
}

const calcu::typing::KeyboardMap* Typing1403::keyboardMap(const calcu::machine::ModelId& m) const {
    const Entry* e = entry(m);
    return e ? &e->map : nullptr;
}

std::optional<calcu::typing::Mapped> KeyboardMap1403::map(const calcu::typing::HostKeyEvent& e) const {
    using calcu::typing::Mapped;
    using calcu::typing::NamedKey;
    using calcu::typing::Press;
    const auto held = [](const char* key) { return Mapped{{Press{KeyId{key}}}, true}; };
    const auto shifted = [](const char* key) { return Mapped{{Press{KeyId{"shift"}}, Press{KeyId{key}}}, false}; };
    // Command or Control on a Mac; Control, Alt or the Windows key elsewhere,
    // but Control+Alt (AltGr).
    const auto& mods = e.mods;
    if (mods.macHost) {
        if (mods.command || mods.control) return std::nullopt;
    } else {
        if (mods.meta) return std::nullopt;
        if (mods.control != mods.alt) return std::nullopt;
    }
    const auto cleared = [&] {
        const char* clear = keys_.cls ? "cls" : "cce";
        return mods.shift ? shifted(clear) : held(clear);
    };
    switch (e.named) {
    case NamedKey::Return:
    case NamedKey::Enter: return held("enter");
    case NamedKey::Up: return held("up");
    case NamedKey::Down: return held("down");
    case NamedKey::Left: return held("left");
    case NamedKey::Backspace: return held(keys_.back);
    case NamedKey::Right: return held("right");
    case NamedKey::Delete: return cleared();
    case NamedKey::Insert:
        if (!keys_.insDel) return std::nullopt;
        return held("ins");
    case NamedKey::Home:
        if (!keys_.cls) return std::nullopt;
        return cleared();
    case NamedKey::Tab: return mods.shift && keys_.shiftMode ? shifted(keys_.mode) : held(keys_.mode);
    case NamedKey::End:
        if (!keys_.sml) return std::nullopt;
        return held("sml");
    case NamedKey::PageUp: return mods.shift ? held("def") : keys_.insDel ? held("del") : shifted("left");
    case NamedKey::PageDown: return keys_.insDel ? held("ins") : shifted("right");
    case NamedKey::Escape: return held(Sc61860Keyboard::kBrk);
    default: break;
    }
    if (e.produced == 0 || !profile_->charKeys) return std::nullopt;
    std::optional<std::vector<Press>> presses = profile_->charKeys(e.produced, nullptr);
    if (!presses || presses->empty()) return std::nullopt;
    if (presses->size() == 1) return Mapped{std::move(*presses), true};
    return Mapped{std::move(*presses), false};
}

} // namespace c1403
