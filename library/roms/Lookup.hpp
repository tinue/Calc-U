#pragma once
#include "roms/Bundle.hpp"
#include "roms/FullSet.hpp"
#include "roms/RomReader.hpp"
#include "roms/RomSet.hpp"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// The one ROM lookup. A
// product calls it once at its start, through its lookUpRoms(): every file
// of the full set is read from the Bundle by exact name and checked by its
// amount (a binary file by its size in bytes, a text file by what the
// product's reader yields), then by the product's added checks. The md5 is
// checked by fetch_roms.sh at build time, never here. The result names
// every file that is missing or bad and says what can run; the product's
// policy says what a bad file costs:
//   AllOrNothing  either every file is good and there is a RomSet in which
//                 everything runs, or there is no RomSet and nothing runs.
//   PerModel      the RomSet holds the good files; a model, variant or
//                 peripheral runs when every file it needs is good. There
//                 is a RomSet when at least one model runs.
// The ROMs are bundled with the product; a second source of ROM files (a
// user's ROM folder) would be added here only.

namespace calcu::roms {

enum class RomPolicy { AllOrNothing, PerModel };

// Who can run with the files of the set: models (each variant) and
// peripherals (each variant) of FullSet::users whose files are all good.
// Whom the full set does not know (a peripheral a product adds outside its
// catalogue) needs no file of it and runs.
struct Runnable {
    std::vector<NeededBy> users;   // catalogue order
    std::vector<NeededBy> known;   // FullSet::users

    // A model with at least one variant (or none) that runs.
    bool model(const machine::ModelId&) const;
    // The model in that variant; std::nullopt is the entry of a model
    // without variants (resolve a default variant before asking).
    bool model(const machine::ModelId&, const std::optional<machine::VariantId>&) const;
    bool peripheral(const machine::PeripheralId&, const std::optional<machine::VariantId>&) const;
    // The models that run, in catalogue order, each once.
    std::vector<machine::ModelId> models() const;
};

// A model (in one variant, or without one) that cannot run, and the files
// it lacks.
struct CannotRun {
    NeededBy who;
    std::vector<std::string> files;
};

struct RomsMissing {
    std::vector<FileProblem> files;   // one row per file
    std::string where;                // Bundle::where()
    RomPolicy policy = RomPolicy::AllOrNothing;
    // PerModel only: the models that run, and those that cannot, in
    // catalogue order.
    std::vector<machine::ModelId> runs;
    std::vector<CannotRun> cannotRun;
};

struct LookupResult {
    std::shared_ptr<const RomSet> set;   // null: nothing runs
    RomsMissing missing;                 // empty files: nothing missing
    Runnable runnable;
    bool ok() const { return set != nullptr; }
};

// `reader` may be null for a product without text files.
LookupResult lookUp(const FullSet&, const Bundle&, const ProductRomReader*, RomPolicy);

// The files of `m` that keep `who` from running: in `variant`, or with
// std::nullopt in any variant; in the order of `m`.
std::vector<std::string> filesMissingFor(const RomsMissing& m,
                                         const std::variant<machine::ModelId, machine::PeripheralId>& who,
                                         const std::optional<machine::VariantId>& variant);

// Whom the message is for: the product its first line names (empty: none)
// and the models the host shows (a GUI: those it has a faceplate for; null:
// every model, as the harness).
struct TextFor {
    std::string product;
    std::function<bool(const machine::ModelId&)> shows;
};

// The message of a lookup with missing or bad files, as text, its lines
// meant to be shown left-aligned as they are. AllOrNothing: that the
// product cannot start, every file with its problem and who needs it, that
// the full set is needed. PerModel: that the product cannot start (no model
// it shows has all its files) or which models can run, then per group of
// the models (and peripherals) that need the same missing or bad files
// those files with their problem; a model the host does not show is not
// named. Then where it looked and how to get the files in a local build.
// The Qt6 view, the Swift window, the Web page and the tools show it; the
// drawn form is the shells'.
std::string describe(const RomsMissing&, const TextFor& = {});

} // namespace calcu::roms
