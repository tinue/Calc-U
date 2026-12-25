#include "Product1403.hpp"

#include <span>
#include <string>
#include <utility>
#include <variant>

#include "Board/Sc61860Keyboard.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/RamCard.hpp"
#include "Machine/TraceRecords.hpp"
#include "roms/FullSet.hpp"

namespace c1403 {

using namespace calcu::machine;

namespace {

// The character generator: code c at 4100 + 5(c - 20) in bank 09, byte 0 the
// rightmost column; outside the Japanese mode 5C and 7E show the glyphs at
// 4484 (backslash) and 447F (tilde) [ROM:pc1403/extrom09.bin@44D7]. The
// PC-1401's, at 807F in its BASIC ROM, has the same glyphs for 20-5F and
// none above [ROM:pc1401/bas-1401.rom@807F]; its 5C is the yen sign.
constexpr std::uint16_t kGlyphs = 0x4100, kBackslash = 0x4484, kTilde = 0x447F;
constexpr std::uint16_t kPc1401Glyphs = 0x807F;
// The PC-1360's: code c at 418B + 5(c - 20) in bank 1, byte 0 the leftmost
// column; the export model draws 5C from 4500 (backslash) and 7E from 44FB
// (tilde) [ROM:pc1360/B1-1360.rom@44EC].
constexpr std::uint16_t kPc1360Glyphs = 0x418B, kPc1360Backslash = 0x4500, kPc1360Tilde = 0x44FB;

// The PC-1350's, in its BASIC ROM: 20-7F at 808A + 5(c - 20), A0-DF behind
// them, then F0-FC, byte 0 the rightmost column; the export model draws 5C
// from 83F0 (backslash) and 7E from 83EB (tilde), the Japanese one the
// table's yen sign and overline, A0-DF (the katakana) and F0-F4
// [ROM:pc1350/bas-1350.rom@8EEF].
constexpr std::uint16_t kPc1350Glyphs = 0x808A, kPc1350Backslash = 0x83F0, kPc1350Tilde = 0x83EB;

// The PC-1261's, in its BASIC ROM: 20-7A at 8045 + 5(c - 20), F0-FD at 834C
// + 5(c - F0), byte 0 the rightmost column; 5C is the yen sign, 60 blank, FB
// pi and FC the root [ROM:pc1261/bas-1261.rom@8045].
constexpr std::uint16_t kPc1261Glyphs = 0x8045, kPc1261Signs = 0x834C;

// The glyph of five bytes at `address` of an image whose first byte is at
// `base`; `mirrored`: byte 0 is the rightmost column.
calcu::harness::Glyph glyphAt(const std::vector<std::uint8_t>& image, std::uint16_t base, std::uint16_t address,
                              std::string text, bool mirrored = true) {
    calcu::harness::Glyph g;
    g.text = std::move(text);
    const std::size_t at = static_cast<std::size_t>(address - base);
    for (std::size_t c = 0; c < 5; ++c) g.columns[c] = image[at + (mirrored ? 4 - c : c)];
    return g;
}

// The glyphs of 21-7E from the table at `glyphs` (code 20 first), the
// backslash and the tilde from places of their own; `base` as glyphAt's.
void addGlyphs(calcu::harness::GlyphFont& f, const std::vector<std::uint8_t>& image, std::uint16_t base, std::uint16_t glyphs,
               std::uint16_t backslash, std::uint16_t tilde, bool mirrored) {
    for (int c = 0x21; c < 0x7F; ++c) {
        const std::uint16_t at = c == 0x5C   ? backslash
                                 : c == 0x7E ? tilde
                                             : static_cast<std::uint16_t>(glyphs + 5 * (c - 0x20));
        f.glyphs.push_back(glyphAt(image, base, at, std::string(1, static_cast<char>(c)), mirrored));
    }
}

// The glyphs from 21 to before `end` in a 32 KB BASIC ROM's table at
// `glyphs`: 5C is the yen sign, 60 none.
void addBasicRomGlyphs(calcu::harness::GlyphFont& f, const std::vector<std::uint8_t>& basic, std::uint16_t glyphs, int end) {
    for (int c = 0x21; c < end; ++c)
        if (c != 0x60)
            f.glyphs.push_back(glyphAt(basic, 0x8000, static_cast<std::uint16_t>(glyphs + 5 * (c - 0x20)),
                                       c == 0x5C ? std::string("¥") : std::string(1, static_cast<char>(c))));
}

// The PC-1350's: the export model's, then what only the Japanese one shows
// and the signs from F5 on.
void addPc1350Glyphs(calcu::harness::GlyphFont& f, const std::vector<std::uint8_t>& basic) {
    addGlyphs(f, basic, 0x8000, kPc1350Glyphs, kPc1350Backslash, kPc1350Tilde, /*mirrored=*/true);
    const auto add = [&](int slot, std::string text) {
        f.glyphs.push_back(glyphAt(basic, 0x8000, static_cast<std::uint16_t>(kPc1350Glyphs + 5 * slot), std::move(text)));
    };
    add(0x5C - 0x20, "¥");
    add(0x7E - 0x20, "‾");
    for (int c = 0xA1; c <= 0xDF; ++c) {
        const int u = 0xFF61 + (c - 0xA1);   // the halfwidth katakana
        add(c - 0x40, {static_cast<char>(0xE0 | (u >> 12)), static_cast<char>(0x80 | ((u >> 6) & 0x3F)),
                       static_cast<char>(0x80 | (u & 0x3F))});
    }
    int slot = 0xA0;   // F0, which looks like the digit 0
    for (const char* text : {"0", "年", "月", "日", "円", "♠", "♥", "♦", "♣", "█", "□", "π", "√"}) add(slot++, text);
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
    // A ROM image, nullptr where it is missing or too short.
    const auto rom = [set](const char* name, std::size_t size) -> const std::vector<std::uint8_t>* {
        const std::vector<std::uint8_t>* image = set ? set->bytes(name) : nullptr;
        return image && image->size() >= size ? image : nullptr;
    };
    DisplayFont1403 fonts;
    calcu::harness::GlyphFont& f = fonts.pc140x;
    f.cellWidth = 5;
    f.cellHeight = 7;
    // The PC-1403's font reads the PC-1401's display as well; the PC-1401's
    // where only its ROM is there. The PC-1460's bank 01 has the PC-1403's.
    const std::vector<std::uint8_t>* bank = rom("PC1403-BANK09.bin", 0x4000);
    if (!bank) bank = rom("PC1460-BANK01.bin", 0x4000);
    if (bank) addGlyphs(f, *bank, 0x4000, kGlyphs, kBackslash, kTilde, /*mirrored=*/true);
    else if (const auto* basic = rom("PC1401-BASIC.bin", 0x8000)) addBasicRomGlyphs(f, *basic, kPc1401Glyphs, 0x60);
    calcu::harness::GlyphFont& g = fonts.pc1360;
    g.cellWidth = 6;
    g.cellHeight = 8;
    g.left = Sc61860Lcd::kDotGlassTextLeft;
    // Both ROM versions have the same glyphs at the same addresses.
    const auto* bank1 = rom("PC1360-BANK1.bin", 0x4000);
    if (!bank1) bank1 = rom("PC1360V2-BANK1.bin", 0x4000);
    if (bank1)
        addGlyphs(g, *bank1, 0x4000, kPc1360Glyphs, kPc1360Backslash, kPc1360Tilde, /*mirrored=*/false);
    calcu::harness::GlyphFont& k = fonts.pc1350;
    k.cellWidth = 6;
    k.cellHeight = 8;
    k.left = Sc61860Lcd::kDotGlassTextLeft;
    const auto* basic1350 = rom("PC1350-BASIC.bin", 0x8000);
    if (!basic1350) basic1350 = rom("PC1350V0-BASIC.bin", 0x8000);
    if (basic1350) addPc1350Glyphs(k, *basic1350);
    calcu::harness::GlyphFont& h = fonts.pc1261;
    h.cellWidth = 5;
    h.cellHeight = 7;
    if (const auto* basic = rom("PC1261-BASIC.bin", 0x8000)) {
        addBasicRomGlyphs(h, *basic, kPc1261Glyphs, 0x7B);
        for (const auto& [code, text] : {std::pair{0xFB, "π"}, std::pair{0xFC, "√"}})
            h.glyphs.push_back(glyphAt(*basic, 0x8000, static_cast<std::uint16_t>(kPc1261Signs + 5 * (code - 0xF0)), text));
    }
    return fonts;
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

// A character a model types on keys of its own, after SHIFT where `shift`;
// `key` nullptr: it has none for it.
struct CharKey {
    char32_t c;
    const char* key;
    bool shift;
};
constexpr CharKey kPc1360Keys[] = {{U':', "colon", false}, {U';', "semicolon", false}, {U'@', "p", true},
                                   {U'√', "o", true},      {U'π', "i", true},          {U'^', "minus", true},
                                   {U'<', "lpar", true},   {U'>', "rpar", true}};
constexpr CharKey kPc1421Keys[] = {{U'(', "rm", false}, {U')', "mplus", false}, {U'π', nullptr, false}};
constexpr CharKey kPc1261Keys[] = {{U'(', "1", true},     {U')', "2", true},   {U',', "o", true},
                                   {U';', "p", true},     {U':', "i", true},   {U'@', "3", true},
                                   {U'π', "0", true},     {U'√', "dot", true}, {U'^', "div", true}};

std::span<const CharKey> ownKeys(const std::string& model) {
    if (model == kPc1360 || model == kPc1350 || model == kPc1350J) return kPc1360Keys;
    if (model == kPc1421) return kPc1421Keys;
    if (model == kPc1261) return kPc1261Keys;
    return {};
}

calcu::typing::TypingProfile typingProfile(const Model1403& m) {
    const TickRate rate = m.cyclesPerSecond;
    const std::span<const CharKey> own = ownKeys(m.id);
    calcu::typing::TypingProfile p;
    p.minHold = calcu::typing::ticksOf(0.060, rate);
    p.typed = calcu::typing::Cadence{calcu::typing::ticksOf(0.060, rate), calcu::typing::ticksOf(0.060, rate)};
    p.queuedWaitsForReadiness = true;
    p.readinessPoll = calcu::typing::ticksOf(0.005, rate);
    // BRK is outside the matrix (TEST 08) and the ROM tests it while a program
    // runs, outside its key wait: it waits for key readiness only briefly. So
    // does a slide switch, the PC-1261's [ROM:pc1261/bas-1261.rom@B2C8].
    p.doesNotWait = [positions = m.keys->positions](const KeyId& k) {
        if (k.value == Sc61860Keyboard::kBrk) return true;
        for (const Sc61860Keyboard::Position& s : positions)
            if (k.value == s.name) return true;
        return false;
    };
    p.doesNotWaitAfter = calcu::typing::ticksOf(0.2, rate);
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
      map(profile, KeyboardMap1403::Keys{hasKey(m, "mode") ? "mode" : "basic", hasKey(m, "cls") ? "cls" : "cce",
                                         hasKey(m, "sml"), hasKey(m, "ins") && hasKey(m, "del"),
                                         !m.keys->positions.empty()}) {}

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
    switch (e.named) {
    case NamedKey::Return:
    case NamedKey::Enter: return held("enter");
    case NamedKey::Up: return held("up");
    case NamedKey::Down: return held("down");
    case NamedKey::Left:
    case NamedKey::Backspace: return held("left");
    case NamedKey::Right: return held("right");
    case NamedKey::Delete:
        if (keys_.insDel) return held("del");
        return mods.shift ? shifted(keys_.clear) : held(keys_.clear);
    case NamedKey::Insert:
        if (!keys_.insDel) return std::nullopt;
        return held("ins");
    case NamedKey::Home:
        if (!keys_.insDel) return std::nullopt;
        return mods.shift ? shifted(keys_.clear) : held(keys_.clear);
    case NamedKey::Tab: return mods.shift && keys_.shiftMode ? shifted(keys_.mode) : held(keys_.mode);
    case NamedKey::End:
        if (!keys_.sml) return std::nullopt;
        return held("sml");
    case NamedKey::PageUp: return mods.shift ? held("def") : shifted("left");
    case NamedKey::PageDown: return shifted("right");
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
