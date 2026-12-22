#include "Product1403.hpp"

#include <span>
#include <string>
#include <utility>
#include <variant>

#include "Board/Sc61860Keyboard.hpp"
#include "AttachKeys1403.hpp"
#include "DapProduct1403.hpp"
#include "Ce126p/Ce126pPaper.hpp"
#include "Machine/Catalogue1403.hpp"
#include "Machine/RamCard.hpp"
#include "Machine/TraceRecords.hpp"
#include "debugger/ListingSymbolReaders.hpp"
#include "roms/FullSet.hpp"
#include "settings/WindowPlace.hpp"

namespace c1403 {

namespace cs = calcu::settings;
using namespace calcu::machine;

namespace {

cs::ProductDecl makeDecl() {
    cs::ProductDecl d;
    d.productName = std::string(kProductName);
    for (const MachineDescriptor& m : catalogue().models()) d.models.push_back(m.model.value);
    d.fallbackModel = kPc1403H;
    d.keys.push_back(cs::family::startupModel());
    d.keys.push_back(cs::family::startupLastModel());
    // A fresh install starts these with their bundled startup presets, which
    // answer the ROM's question whether to clear the memory; the PC-1360's
    // also puts in a card: it has no RAM of its own and shows only `*`
    // without one. The PC-1401 and PC-1402 ask nothing.
    for (const std::string& m : d.models)
        d.keys.push_back(cs::family::presetFor(m, m == kPc1403H ? "examples:startup/default-pc1403h.pc1403h"
                                                  : m == kPc1403 ? "examples:startup/default-pc1403.pc1403"
                                                  : m == kPc1360 ? "examples:startup/default-pc1360.pc1360"
                                                                 : ""));
    d.keys.push_back(cs::family::saveFolder());
    d.keys.push_back(cs::family::traceFolder());
    d.keys.push_back(cs::family::traceMaxFileSizeMb());
    d.keys.push_back(cs::family::traceLocation());
    d.keys.push_back(cs::family::soundVolume());
    d.keys.push_back(cs::family::appLogLevel());
    // The DAP server (VS Code); Settings ▸ Debugger in the Qt app.
    d.keys.push_back(cs::family::dapEnabled());
    d.keys.push_back(cs::family::dapPort(kDefaultDapPort));
    // The GUI's: Load Preset…'s and Host Drive…'s folders, the program loader's, the window's place.
    d.keys.push_back(cs::family::openFolder(kPresetsFolder));
    d.keys.push_back(cs::family::openFolder(cs::family::kHostDriveFolder));
    for (cs::KeyDecl& k : cs::family::programFolders()) d.keys.push_back(std::move(k));
    for (cs::KeyDecl& k : cs::family::windowPlace("", kDefaultWindowWidth, kDefaultWindowHeight))
        d.keys.push_back(std::move(k));
    return d;
}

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
// backslash and the tilde from places of their own.
void addGlyphs(calcu::harness::GlyphFont& f, const std::vector<std::uint8_t>& bank, std::uint16_t glyphs,
               std::uint16_t backslash, std::uint16_t tilde, bool mirrored) {
    for (int c = 0x21; c < 0x7F; ++c) {
        const std::uint16_t at = c == 0x5C   ? backslash
                                 : c == 0x7E ? tilde
                                             : static_cast<std::uint16_t>(glyphs + 5 * (c - 0x20));
        f.glyphs.push_back(glyphAt(bank, 0x4000, at, std::string(1, static_cast<char>(c)), mirrored));
    }
}

// The machine's trace records into the library's trace file.
class Recorder1403 final : public calcu::debugger::TraceRecorder {
public:
    explicit Recorder1403(TraceRecords& r) : records_(&r) {}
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
    std::string buttonFileName() const override { return "CALCU1403_TRACE.bin"; }
    void machineGone() override { records_ = nullptr; }

private:
    TraceRecords* records_;
};

// The suffixes of a Calc-U-1403 preset: one per model of `catalogue`.
std::vector<std::string> presetExtensions(const Catalogue& catalogue) {
    std::vector<std::string> out;
    for (const MachineDescriptor& m : catalogue.models()) out.push_back(cs::presetSuffix(m.model.value));
    return out;
}

calcu::debugger::DebuggerSetup debuggerSetup() {
    calcu::debugger::DebuggerSetup d;
    d.trace.recorder = [](Machine& m) -> std::unique_ptr<calcu::debugger::TraceRecorder> {
        TraceRecords* r = first<TraceRecords>(m);
        return r ? std::make_unique<Recorder1403>(*r) : nullptr;
    };
    // The preset format leaves pause:, step:, resume: undefined on the Sharp
    // models; the harness's debugger commands need no steps.
    d.runControlSteps = [](const ModelId&) { return false; };
    d.symbolReaders = calcu::debugger::listingSymbolReaders();
    // The console's mini-assembler: cuasm's sc61860, the listing's qualifier keys.
    d.miniAsm.cpus = {{"sc61860", calcu::machine::DebugTargetId{"SC61860"}}};
    d.miniAsm.keys = calcu::debugger::attach::forEveryModel(attachKeys1403());
    return d;
}

} // namespace

const cs::ProductDecl& settingsDecl() {
    static const cs::ProductDecl decl = makeDecl();
    return decl;
}

// Per model: a model starts with its own files, whatever another lacks.
calcu::roms::LookupResult lookUpRoms(const calcu::roms::Bundle& bundle, const Catalogue& catalogue) {
    const calcu::roms::FullSet set = calcu::roms::fullSet(catalogue);
    return calcu::roms::lookUp(set, bundle, nullptr, calcu::roms::RomPolicy::PerModel);
}

DisplayFont1403 displayFont(const calcu::roms::RomSet* set) {
    DisplayFont1403 fonts;
    calcu::harness::GlyphFont& f = fonts.pc140x;
    f.cellWidth = 5;
    f.cellHeight = 7;
    // The PC-1403's font reads the PC-1401's display as well; the PC-1401's
    // where only its ROM is there.
    if (const std::vector<std::uint8_t>* bank = set ? set->bytes("PC1403-BANK09.bin") : nullptr;
        bank && bank->size() >= 0x4000) {
        addGlyphs(f, *bank, kGlyphs, kBackslash, kTilde, /*mirrored=*/true);
    } else if (const std::vector<std::uint8_t>* basic = set ? set->bytes("PC1401-BASIC.bin") : nullptr;
               basic && basic->size() >= 0x8000) {
        for (int c = 0x21; c < 0x60; ++c)
            f.glyphs.push_back(glyphAt(*basic, 0x8000, static_cast<std::uint16_t>(kPc1401Glyphs + 5 * (c - 0x20)),
                                       c == 0x5C ? std::string("¥") : std::string(1, static_cast<char>(c))));
    }
    calcu::harness::GlyphFont& g = fonts.pc1360;
    g.cellWidth = 6;
    g.cellHeight = 8;
    g.left = Sc61860Lcd::kPc1360TextLeft;
    if (const std::vector<std::uint8_t>* bank = set ? set->bytes("PC1360-BANK1.bin") : nullptr;
        bank && bank->size() >= 0x4000)
        addGlyphs(g, *bank, kPc1360Glyphs, kPc1360Backslash, kPc1360Tilde, /*mirrored=*/false);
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

calcu::parts::LibraryPartsSetup librarySetup(ProductData1403& data, cs::SettingsFile& settings,
                                             const calcu::settings::Paths& paths, calcu::roms::LookupResult roms,
                                             bool hostFolders, const std::string& mediaFolder,
                                             const std::string& cardsFolder) {
    data.machines.takeRamCards(cardsFolder);
    calcu::parts::LibraryPartsSetup s;
    s.machines = &data.machines;
    s.settings = &settings;
    s.paths = &paths;
    s.roms = std::move(roms);
    s.typing = &data.typing;
    s.presetRules = &data.rules;
    s.debugger = debuggerSetup();
#ifndef __EMSCRIPTEN__
    // The DAP server, on every host but the Web; its display read with the
    // font of the host's ROM set.
    data.dap = dapProduct1403(data.font);
    s.dap = &data.dap;
#endif
    s.productName = std::string(kProductName);
    s.presetExtensions = presetExtensions(data.machines.catalogue());
    s.programLoader = [&data](const ModelId&) -> calcu::opening::ProgramLoader& { return data.loader; };
    s.openLimits = calcu::opening::outsideLimits(kMaxOpenBytes);
    s.hostFolders = hostFolders;
    s.mediaKinds = {calcu::media::floppyKind(data.floppyCodec, calcu::media::bundledFloppies(mediaFolder)),
                    calcu::media::cassetteKind(data.cassetteCodec, calcu::media::bundledCassettes(mediaFolder)),
                    ramCardKind(data.ramCardCodec, cardsFolder)};
    s.papers = {calcu::paper::PrinterPaper{calcu::machine::PeripheralId{kCe126p}, ce126ppaper::description()}};   // the CE-126P owns the paper panel
    return s;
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
// PC-1360 has : and ; on keys of their own and its shifted characters
// elsewhere: @ on P, √ on O, π on I, ^ on -, < on ( and > on )
// [ROM:pc1360/B0-1360.rom@4708].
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

std::span<const CharKey> ownKeys(const std::string& model) {
    if (model == kPc1360) return kPc1360Keys;
    if (model == kPc1421) return kPc1421Keys;
    return {};
}

calcu::typing::TypingProfile typingProfile(TickRate rate, std::span<const CharKey> own) {
    calcu::typing::TypingProfile p;
    p.minHold = calcu::typing::ticksOf(0.060, rate);
    p.typed = calcu::typing::Cadence{calcu::typing::ticksOf(0.060, rate), calcu::typing::ticksOf(0.060, rate)};
    p.queuedWaitsForReadiness = true;
    p.readinessPoll = calcu::typing::ticksOf(0.005, rate);
    // BRK is outside the matrix (TEST 08) and the ROM tests it while a program
    // runs, outside its key wait: it waits for key readiness only briefly.
    p.doesNotWait = [](const KeyId& k) { return k.value == Sc61860Keyboard::kBrk; };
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
    : model(m.id), profile(typingProfile(m.cyclesPerSecond, ownKeys(m.id))),
      map(profile, KeyboardMap1403::Keys{hasKey(m, "mode") ? "mode" : "basic", hasKey(m, "cls") ? "cls" : "cce",
                                         hasKey(m, "sml"), hasKey(m, "ins") && hasKey(m, "del")}) {}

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
    case NamedKey::Tab: return held(keys_.mode);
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
