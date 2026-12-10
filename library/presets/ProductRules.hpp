#pragma once
#include "machine/Catalogue.hpp"
#include "machine/Display.hpp"
#include "machine/EmulatedTime.hpp"
#include "machine/Ids.hpp"
#include "machine/Machine.hpp"
#include "sessions/Operation.hpp"
#include "startup/MachinePlan.hpp"
#include <cstdint>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// What a product tells the loader: per model, when its machine is idle, what
// is done after the build, the picture `screenshot` writes and the comparison
// of `expect`; the markers of preset.md §7; and the product's own keywords.
// The library names no model and no product.

namespace calcu::presets {

class RunContext;
class ReadContext;
class Vocabulary;
struct LoadPlan;

// The memory modules a program's source names (cuasm's `.mem`, `.mem1` and
// `.mem2`, dashless lower case: "ce163f"); empty: none. The debugger plugs
// them in on top of the preset it starts from.
struct SourceModules {
    std::string mem, mem1, mem2;
    bool empty() const { return mem.empty() && mem1.empty() && mem2.empty(); }
};

// The outcome of an item or of the after-build step: !ok stops the preset
// there. `result`: what a harness command shows (`elapsed-time
// report`).
struct ItemResult {
    bool ok = true;
    std::string reason;
    std::string result;
};

enum class Applies { Yes, NotForThisModel, Undefined };

// How long a model's machine must wait without a break to be settled (or
// finished, when its program has ended too; machine/Idle.hpp answers the
// questions from the machine's idle signals), asked every `sample` ticks:
// a stretch the product chose for a machine reason (100 ms asked every 1 ms
// for the TI, 20 frames asked every frame for the Sharp models).
struct IdleRule {
    machine::Seconds stretch{0.0};
    machine::Ticks sample = 1;
};

// The text of `expect:` / `not-expect:` (Expect.hpp): the literal text, or
// the regular expression between slashes, parsed and compiled when the preset is read.
struct ExpectText {
    std::string text;                  // the literal text (`\/` read as `/`), or the expression's source
    std::optional<std::regex> regex;   // set for `/…/`
    std::string written;               // as written, for messages
};
// What the product's comparison found.
struct ExpectReading {
    bool displayOff = false;
    bool found = false;
    std::string shows;   // what the display shows, for the reason
};

// The forms a place key takes: `<ID>[:<variant>]`, `{ name: <ID> }` (always
// taken), `{ file: … }` (read by the media area's resolver; refused without
// one).
struct PlaceKeyRule {
    bool bare = true;
    bool byFile = true;
    // The sentence for a `{ file: }` the place does not take (Calc-U-59's
    // slot-1); empty: the reader's own.
    std::string noFile;
};

class ModelRules {
public:
    virtual ~ModelRules() = default;
    virtual IdleRule idle() const = 0;
    // After the build and before the first section.
    virtual sessions::Task<ItemResult> afterBuild(RunContext&) { co_return ItemResult{}; }
    // The picture of the display as PNG bytes (the product's), or nullopt.
    virtual std::optional<std::vector<std::uint8_t>> screenshot(machine::Machine&, const machine::DisplayOutput&) = 0;
    // Whether the display shows the text.
    virtual ExpectReading compare(machine::Machine&, const machine::DisplayOutput&, const ExpectText&) = 0;
    // The refusal of an `expect:` / `not-expect:` text (keyword
    // "expect:" or "not-expect:") the comparison cannot take, when the preset
    // is read; nullopt: taken. A TI model takes a number only.
    virtual std::optional<std::string> checkExpect(const ExpectText&, std::string_view keyword) const {
        (void)keyword;
        return std::nullopt;
    }
    // The markers of preset.md §7 for this model.
    virtual Applies applies(std::string_view keyword) const {
        (void)keyword;
        return Applies::Yes;
    }
    virtual PlaceKeyRule placeKey(const machine::PlaceName&) const { return {}; }
    // One check once every header key is read (the place keys in
    // `plan.places`, the product's in ReadContext::kept), for pairs of keys
    // that do not go together; errors through ReadContext::error at the line
    // of the later key. (A header key puts its requests into the plan through
    // ReadContext::addPeripheral and setContentAt.)
    virtual void checkHeader(const LoadPlan& plan, ReadContext&) const { (void)plan; }
    // The places and peripherals of a source's modules, each replacing what
    // the preset puts in that place; or why they cannot be plugged in (a
    // sentence). A model without memory modules takes none.
    virtual std::variant<std::vector<machine::PeripheralRequest>, std::string> placesFor(
        const SourceModules& modules, const machine::Catalogue&) const {
        if (modules.empty()) return std::vector<machine::PeripheralRequest>{};
        return std::string("This model takes no memory module (the source's .mem)");
    }
};

class ProductRules {
public:
    virtual ~ProductRules() = default;
    virtual std::string_view productName() const = 0;       // for the notices
    virtual ModelRules& forModel(const machine::ModelId&) = 0;
    virtual void addKeywords(Vocabulary&) {}                // header keys, sections, steps
};

} // namespace calcu::presets
