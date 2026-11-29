#include "Product1403.hpp"

#include <string>
#include <utility>

#include "Machine/Catalogue1403.hpp"
#include "Machine/TraceRecords.hpp"
#include "roms/FullSet.hpp"

namespace c1403 {

namespace cs = calcu::settings;
using namespace calcu::machine;

namespace {

cs::ProductDecl makeDecl() {
    cs::ProductDecl d;
    d.productName = "Calc-U-1403";
    d.models = {kPc1403H, kPc1403};
    d.fallbackModel = kPc1403H;
    d.keys.push_back(cs::family::startupModel());
    d.keys.push_back(cs::family::startupLastModel());
    d.keys.push_back(cs::family::presetFor(kPc1403H));
    d.keys.push_back(cs::family::presetFor(kPc1403));
    d.keys.push_back(cs::family::saveFolder());
    d.keys.push_back(cs::family::traceFolder());
    d.keys.push_back(cs::family::traceMaxFileSizeMb());
    d.keys.push_back(cs::family::traceLocation());
    d.keys.push_back(cs::family::appLogLevel());
    return d;
}

// The character generator: code c at 4100 + 5(c - 20) in bank 09, byte 0 the
// rightmost column; outside the Japanese mode 5C and 7E show the glyphs at
// 4484 (backslash) and 447F (tilde) [ROM:pc1403/extrom09.bin@44D7].
constexpr std::uint16_t kGlyphs = 0x4100, kBackslash = 0x4484, kTilde = 0x447F;

calcu::harness::Glyph glyphAt(const std::vector<std::uint8_t>& bank, std::uint16_t address, std::string text) {
    calcu::harness::Glyph g;
    g.text = std::move(text);
    const std::size_t at = address - 0x4000u;
    for (int c = 0; c < 5; ++c) g.columns[static_cast<std::size_t>(c)] = bank[at + static_cast<std::size_t>(4 - c)];
    return g;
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

} // namespace

const cs::ProductDecl& settingsDecl() {
    static const cs::ProductDecl decl = makeDecl();
    return decl;
}

// Per model: a model starts with its own files, whatever another lacks.
calcu::roms::LookupResult lookUpRoms(const calcu::roms::Bundle& bundle) {
    static const calcu::roms::FullSet set = calcu::roms::fullSet(c1403::catalogue());
    return calcu::roms::lookUp(set, bundle, nullptr, calcu::roms::RomPolicy::PerModel);
}

calcu::harness::GlyphFont displayFont(const calcu::roms::RomSet* set) {
    calcu::harness::GlyphFont f;
    f.cellWidth = 5;
    f.cellHeight = 7;
    const std::vector<std::uint8_t>* bank = set ? set->bytes("PC1403-BANK09.bin") : nullptr;
    if (!bank || bank->size() < 0x4000) return f;
    for (int c = 0x21; c < 0x7F; ++c) {
        const std::string text(1, static_cast<char>(c));
        if (c == 0x5C) f.glyphs.push_back(glyphAt(*bank, kBackslash, text));
        else if (c == 0x7E) f.glyphs.push_back(glyphAt(*bank, kTilde, text));
        else f.glyphs.push_back(glyphAt(*bank, static_cast<std::uint16_t>(kGlyphs + 5 * (c - 0x20)), text));
    }
    return f;
}

const Catalogue& Machines1403::catalogue() const { return c1403::catalogue(); }

MachineBuilder& Machines1403::builder() {
    static Builder1403 b;
    return b;
}

// Text is typed as the keys print it: digits, letters (upper case is the
// PC-1403's default), space and the operators on their own keys, and the
// characters of the shifted key table (bank 08, 42EC) as SHIFT then the key;
// SHIFT holds for the next key, as on the machine.
Typing1403::Typing1403() {
    constexpr TickRate rate = 256'000;
    profile_.minHold = calcu::typing::ticksOf(0.060, rate);
    profile_.typed = calcu::typing::Cadence{calcu::typing::ticksOf(0.060, rate), calcu::typing::ticksOf(0.060, rate)};
    profile_.queuedWaitsForReadiness = true;
    profile_.readinessPoll = calcu::typing::ticksOf(0.005, rate);
    profile_.charKeys = [](char32_t c, const calcu::typing::TypingSupport*)
        -> std::optional<std::vector<calcu::typing::Press>> {
        using calcu::typing::Press;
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
        if (shift) return std::vector<Press>{Press{KeyId{"shift"}}, Press{KeyId{key}}};
        return std::vector<Press>{Press{KeyId{key}}};
    };
    profile_.enter = KeyId{"enter"};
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
    return d;
}

} // namespace c1403
