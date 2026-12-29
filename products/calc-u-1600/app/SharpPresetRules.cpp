#include "app/SharpPresetRules.hpp"

#include "Display/DisplayOutputText.hpp"
#include "Display/LcdScreenshot.hpp"
#include "Machine/SharpCatalogue.hpp"
#include "Machine/SharpProductKinds.hpp"
#include "app/SharpDisplayLines.hpp"
#include "formats/Png.hpp"
#include "presets/Engine.hpp"
#include "presets/Expect.hpp"
#include "presets/IdleWatch.hpp"
#include "typing/Awaitable.hpp"

#include <algorithm>
#include <cctype>

namespace cu1600 {

using calcu::presets::Applies;
using calcu::presets::ItemResult;

const ScreenSizeMm& sharpScreenSize(const calcu::machine::ModelId& m) {
    return m.value == sharp::kPC1600 ? kPC1600ScreenMm : kPC1500ScreenMm;
}

std::vector<std::uint8_t> screenPng(const calcu::machine::DisplayOutput& o, const ScreenSizeMm& size) {
    const GrayImage image = renderLcdImage(lcdBitmapOf(o), size);
    calcu::formats::PngWriter png(image.width, image.height, image.pixelsPerMeter());
    std::vector<std::uint8_t> row(static_cast<std::size_t>(image.width) * 3);
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            const std::uint8_t g = image.pixels[static_cast<std::size_t>(y) * image.width + x];
            row[static_cast<std::size_t>(x) * 3] = row[static_cast<std::size_t>(x) * 3 + 1] =
                row[static_cast<std::size_t>(x) * 3 + 2] = g;
        }
        png.addRows(row.data(), 1);
    }
    return png.finish();
}

bool SharpModelRules::pc1600() const { return m_model == sharp::kPC1600; }

calcu::presets::IdleRule SharpModelRules::idle() const {
    // Settled after 20 frames (a frame: 1/60 s of emulated time, as the
    // cores count it; the cores' signals look at this frame and the last),
    // asked every frame.
    calcu::presets::IdleRule r;
    r.stretch = calcu::machine::Seconds(20.0 / 60.0);
    const calcu::machine::TickRate rate = sharp::sharpCatalogue().model(calcu::machine::ModelId{m_model})->tickRate;
    r.sample = rate / 60;
    return r;
}

calcu::sessions::Task<ItemResult> SharpModelRules::afterBuild(calcu::presets::RunContext& run) {
    // A PC-1500 or PC-1500A whose ROM stops at `NEW0? :CHECK` (a
    // memory change at power-on) gets CL, as a user would press it, at most
    // five times; the PC-1600 presses nothing.
    if (pc1600()) co_return ItemResult{};
    calcu::typing::TypingEngine* engine = run.typing();
    if (!engine) co_return ItemResult{};
    calcu::presets::IdleWatch watch(idle());
    for (int attempt = 0; attempt < 5; ++attempt) {
        calcu::machine::Machine* m = run.machine();
        if (!m) break;
        bool asks = false;
        for (const std::string& row : displayLines(*m, m->readDisplay()).rows)
            asks = asks || row.find("NEW0?") != std::string::npos;
        if (!asks) break;
        // Named locals, not temporaries in the co_await expressions: GCC 13
        // ends in an internal compiler error on those (CI on 0f1d319).
        std::vector<calcu::typing::Press> presses;
        presses.push_back(calcu::typing::Press{calcu::machine::KeyId{"cl"}});
        const calcu::typing::TypeResult t = co_await calcu::typing::typeAndWait(run.op(), *engine, presses);
        if (!t.done) co_return ItemResult{false, t.reason, {}};
        std::optional<calcu::machine::Ticks> limit;
        if (calcu::machine::Machine* now = run.machine()) limit = now->descriptor().tickRate * 12;
        co_await watch.wait(run.op(), limit);
    }
    co_return ItemResult{};
}

std::optional<std::vector<std::uint8_t>> SharpModelRules::screenshot(calcu::machine::Machine&,
                                                                     const calcu::machine::DisplayOutput& o) {
    return screenPng(o, sharpScreenSize(calcu::machine::ModelId{m_model}));
}

calcu::presets::ExpectReading SharpModelRules::compare(calcu::machine::Machine& m, const calcu::machine::DisplayOutput& o,
                                                       const calcu::presets::ExpectText& e) {
    return calcu::presets::readingOf(o.on, o.on ? displayLines(m, o).rows : std::vector<std::string>{}, e);
}

Applies SharpModelRules::applies(std::string_view k) const {
    // preset.md §7, the three Sharp columns, for the keywords Calc-U-1600's
    // vocabulary has (the reader refuses the TI's as unknown before).
    if (k == "pause" || k == "pause-on-start" || k == "step" || k == "resume") return Applies::Undefined;
    if (k == "debug-panel") return Applies::NotForThisModel;
    if (!pc1600() && (k == "slot-2" || k == "floppy" || k == "slot-2-rom"))
        return Applies::NotForThisModel;
    return Applies::Yes;
}

void SharpModelRules::checkHeader(const calcu::presets::LoadPlan& plan, calcu::presets::ReadContext& ctx) const {
    // The CE-1600P and the CE-158 not together, at the
    // line of the later key.
    const calcu::presets::PlaceRequest *printer = nullptr, *interface = nullptr;
    for (const auto& r : plan.places) {
        if (r.request.peripheral.value == sharp::kCE1600P) printer = &r;
        if (r.request.peripheral.value == sharp::kCE158) interface = &r;
    }
    if (printer && interface)
        ctx.error(std::max(printer->line, interface->line), "The CE-1600P and the CE-158 cannot be used together.");
    // The PC-1500's host drive is a module, and the slot takes one: the folder
    // goes to the module of slot-1: when that one takes a folder.
    const std::vector<calcu::machine::PeripheralRequest> fromKeys = ctx.headerPeripherals();
    for (const auto& h : fromKeys)
        for (const auto& r : plan.places) {
            if (!(r.request.place == h.place) || h.place.steps.front().value != sharp::kSlot1) continue;
            const auto* module = ctx.catalogue().peripheral(r.request.peripheral);
            if (module && module->takesHostFolder) ctx.giveToPlaceKey(h.place);
            else
                ctx.error(r.line, "The host drive takes " + h.place.steps.front().value + " of the " + m_model +
                                      ", so host-drive: and " + h.place.steps.front().value + ": cannot be used together.");
        }
    checkSharpHeader(plan, ctx);
}

namespace {

std::string dashless(std::string_view s) {
    std::string out;
    for (const char c : s)
        if (std::isalnum(static_cast<unsigned char>(c))) out += char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

} // namespace

const calcu::machine::PeripheralDescriptor* moduleOfSource(const calcu::machine::Catalogue& c, std::string_view name) {
    const std::string want = name == "cus256" ? std::string("256kcustom") : dashless(name);
    for (const calcu::machine::PeripheralDescriptor& p : c.peripherals())
        if (dynamic_cast<const sharp::ModuleDefinitionData*>(p.productData.get()) && dashless(p.name) == want) return &p;
    return nullptr;
}

calcu::presets::SourceSlots SharpModelRules::sourceSlots() const {
    using calcu::machine::PlaceName;
    using calcu::presets::SourceModules;
    using calcu::presets::SourceSlot;
    static const std::vector<SourceSlot> kPc1600Slots{{&SourceModules::mem1, PlaceName{sharp::kSlot1}},
                                                      {&SourceModules::mem2, PlaceName{sharp::kSlot2}}};
    static const std::vector<SourceSlot> kPc1500Slot{{&SourceModules::mem, PlaceName{sharp::kSlot1}}};
    return {pc1600() ? kPc1600Slots : kPc1500Slot, moduleOfSource};
}

calcu::presets::ModelRules& SharpPresetRules::forModel(const calcu::machine::ModelId& m) {
    if (m.value == sharp::kPC1600) return m_pc1600;
    return m_pc1500;
}

} // namespace cu1600
