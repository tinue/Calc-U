#include "startup/StartupPart.hpp"
#include "machine/Names.hpp"
#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"
#include "sessions/MachineSession.hpp"
#include "settings/Startup.hpp"
#include <algorithm>
#include <string_view>
#include <utility>

namespace calcu::startup {

using machine::listText;
using machine::Machine;
using machine::ModelId;
using machine::PlacePath;
using machine::VariantId;
using sessions::CommandOutcome;
using sessions::Done;
using sessions::Operation;
using sessions::OperationContext;
using sessions::OperationResult;
using sessions::Refused;
using sessions::SessionContext;
using sessions::StartOperation;
using sessions::Task;
using sessions::Value;

namespace {

// "a/jack" as placeText writes it.
PlacePath placeFrom(std::string_view text) {
    PlacePath p;
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t end = std::min(text.find('/', at), text.size());
        if (end > at) p.steps.push_back(machine::PlaceName{std::string(text.substr(at, end - at))});
        at = end + 1;
    }
    return p;
}

// How many the place holds at once: on the machine for one step, on the
// peripheral plugged in at the prefix otherwise; 0 when there is no such place.
int takesAtOnce(const Machine& m, const machine::Plugged& plugged, const machine::Catalogue& cat,
                const PlacePath& place) {
    if (place.steps.empty()) return 0;
    if (place.steps.size() == 1) {
        const machine::PlaceDescriptor* d = m.descriptor().place(place.steps.front());
        return d ? d->takesAtOnce : 0;
    }
    PlacePath prefix = place;
    prefix.steps.pop_back();
    for (const auto& e : plugged.byPlace)
        if (e.place == prefix)
            if (const auto info = cat.place(e.peripheral, place.steps.back())) return info->place->takesAtOnce;
    return 0;
}

std::vector<const machine::PlugEntry*> entriesAt(const machine::Plugged& plugged, const PlacePath& place) {
    std::vector<const machine::PlugEntry*> out;
    for (const auto& e : plugged.byPlace)
        if (e.place == place) out.push_back(&e);
    return out;
}

Refused anotherRuns() { return Refused{sessions::kAnotherOperationRuns}; }

} // namespace

StartupPart::StartupPart(StartupSetup s) : setup_(s) {}

roms::TextFor StartupPart::romsText() const {
    return {setup_.productName, [this](const ModelId& m) { return setup_.control.hostDraws(m); }};
}

void StartupPart::machineChanged(SessionContext& c) {
    // On every new machine, whoever built it. A file that is not writable
    // keeps it until the product quits (the start said why).
    const Machine* m = c.machine();
    if (!m) return;
    // The machine of a start that took another model because the one the
    // settings name cannot run: last-model keeps that one for when its
    // files are there.
    if (keepLastModel_) {
        keepLastModel_ = false;
        return;
    }
    const auto w = setup_.settings.set("startup", "last-model", m->model().value);
    // Once: a write that fails fails the same way on every machine.
    if (!w.ok && setup_.settings.writable() && !lastModelWarned_) {
        lastModelWarned_ = true;
        c.appLog().warn(settings::notSavedLine("[startup] last-model", w));
    }
}

void StartupPart::operationEnded(SessionContext& c) {
    if (setup_.control.takeRegularSpeedDue()) c.setCommandedSpeed(pacing::Speed::Regular);
    // The start's operation is the first after `start`; one that built
    // nothing leaves last-model to the next machine.
    if (started_ && !startEnded_) {
        startEnded_ = true;
        if (!setup_.control.lastBuild()) keepLastModel_ = false;
    }
}

Task<OperationResult> StartupPart::builtInDefault(OperationContext& c, StartRom rom, BuildOrigin origin) {
    if (auto refused = setup_.control.build(c.session(), builtInPlan(setup_.control, rom), origin))
        co_return OperationResult{false, refused->reason};
    tellStartRom(c.session(), setup_.control, rom);
    co_await setup_.control.untilKeyReady(c);
    co_return OperationResult{};
}

Task<OperationResult> StartupPart::buildFor(OperationContext& c, ModelId model, std::string preset,
                                            BuildOrigin origin) {
    SessionContext& s = c.session();
    PresetLoader* loader = setup_.loader;
    const bool ofSettings = preset.empty();
    if (ofSettings && loader) preset = settings::startupPreset(setup_.settings, model.value);   // without a loader [preset] is not read
    const StartRom rom = startRom(setup_.control, setup_.settings, model);
    if (preset.empty() || !loader) co_return co_await builtInDefault(c, rom, origin);
    // A preset the start names is the user's: with `model:` it does not follow [rom].
    PresetTarget target{model, rom.variant, ofSettings};
    const PresetLoad load = co_await loader->load(preset, std::move(target), setup_.control, c);
    if (ofSettings && load.outcome != PresetLoad::Outcome::CannotLoad) tellStartRom(s, setup_.control, rom);
    switch (load.outcome) {
    case PresetLoad::Outcome::CannotLoad:
        s.notice("The startup preset of the " + model.value + " could not be loaded: " + load.reason + ". The " +
                 model.value + " starts as its built-in default machine.");
        s.appLog().warn("The startup preset " + preset + " of the " + model.value + " could not be loaded: " +
                        load.reason + "; the built-in default machine was started.");
        co_return co_await builtInDefault(c, rom, origin);
    case PresetLoad::Outcome::FailedWhileRunning:   // the machine stays as far as it got
        s.notice("The startup preset of the " + model.value + " stopped: " + load.reason + ".");
        s.appLog().warn("The startup preset " + preset + " of the " + model.value + " stopped: " + load.reason +
                        "; the machine stays as far as the preset got.");
        co_return OperationResult{};
    case PresetLoad::Outcome::Built: break;
    }
    if (!s.machine()) co_return OperationResult{false, sessions::kNoMachine};
    co_await setup_.control.untilKeyReady(c);
    co_return OperationResult{};
}

Task<OperationResult> StartupPart::switchVariant(OperationContext& c, VariantId v) {
    Machine* m = c.session().machine();
    if (!m) co_return OperationResult{false, sessions::kNoMachine};
    if (auto refused = setup_.control.build(c.session(), setup_.control.variantPlan(*m, std::move(v)), BuildOrigin::VariantSwitch))
        co_return OperationResult{false, refused->reason};
    co_await setup_.control.untilKeyReady(c);
    co_return OperationResult{};
}

Task<OperationResult> StartupPart::changePlug(OperationContext& c, PlugChange ch) {
    co_await setup_.control.change(c, std::move(ch));
    co_return OperationResult{};
}

Task<OperationResult> StartupPart::restart(OperationContext& c, Restart what) {
    Machine* m = c.session().machine();
    if (!m) co_return OperationResult{false, sessions::kNoMachine};
    c.session().machineSession().dropInput();
    switch (what) {
    case Restart::Reset: m->reset(); break;
    case Restart::ColdBoot: m->coldBoot(); break;
    case Restart::PowerCycle: m->powerCycle(); break;
    }
    // The parts are told of a Reset and a Cold boot before the
    // run to key readiness (the run control's pause-at-start holds it).
    if (what == Restart::Reset) c.session().tellRestarted(sessions::Restart::Reset);
    if (what == Restart::ColdBoot) c.session().tellRestarted(sessions::Restart::ColdBoot);
    co_await setup_.control.untilKeyReady(c);   // the clocks: PeripheralsPart::operationEnded
    co_return OperationResult{};
}

void StartupPart::attach(sessions::SessionSetup& setup) {
    const machine::Catalogue& cat = setup_.control.product().catalogue();
    const roms::RomsMissing& romsMissing = setup_.control.romsMissing();
    // Files are missing or bad: the frontends show them while nothing has
    // started (without a model that can run, nothing starts).
    if (!romsMissing.files.empty()) {
        auto p = std::make_shared<RomsMissingState>();
        p->missing = romsMissing;
        p->text = roms::describe(p->missing, romsText());
        setup.stateTopic(kRomsMissingTopic).set(std::move(p));
    }

    // The start: accepted once per app session, not while an operation runs.
    setup.command(sessions::kStartCommand, [this, &cat, &romsMissing](const Value& args, SessionContext& c) -> CommandOutcome {
        if (started_) return Refused{kStartedAlready};
        if (c.busy()) return anotherRuns();
        const std::vector<ModelId> runs = setup_.control.runnableModels();
        if (runs.empty()) {
            if (romsMissing.files.empty()) {
                c.appLog().error("Cannot start: no model can run.");
                return Refused{"No model can run."};
            }
            const std::string missing = roms::describe(romsMissing, romsText());   // "… cannot start: …"
            c.appLog().error(missing);
            return Refused{missing};
        }
        std::vector<std::string> runNames;
        for (const auto& m : runs) runNames.push_back(m.value);
        // A model the settings name that cannot run: the first that can, the settings as they are.
        const ModelId wanted{settings::startupModel(setup_.settings)};
        ModelId model{settings::startupModel(setup_.settings, runNames)};
        std::string notice;
        if (model != wanted) notice = *setup_.control.cannotRun(wanted) + " The " + model.value + " starts.";
        bool picked = false;   // the start names a model that runs, or a preset for one
        const std::string named = sessions::textArg(args, "model");
        const std::string preset = sessions::textArg(args, "preset");
        if (!named.empty()) {
            if (const auto* m = machine::modelNamed(cat, named)) {
                if (const auto why = setup_.control.cannotRun(m->model)) {
                    notice = *why + " The " + model.value + " starts.";
                    const auto files = setup_.control.missingFiles(m->model);
                    c.appLog().warn("The start names the " + m->model.value + ", which cannot run (" +
                                    (files.empty() ? *why : listText(files)) + "); the startup model, the " +
                                    model.value + ", is used.");
                } else {
                    model = m->model;
                    picked = true;
                    notice.clear();
                }
            } else {
                c.notice("There is no model \"" + named + "\"; the startup model is used.");
                c.appLog().warn("The start names the model \"" + named + "\", which the product does not have; the startup model, the " +
                                model.value + ", is used.");
            }
        } else if (!preset.empty() && setup_.loader) {
            // A preset for other models than the startup model: the default
            // model of its family, else another that runs. A preset with
            // `family:` is refused on any other model.
            std::vector<ModelId> of = setup_.loader->modelsOf(preset);
            if (!of.empty() && std::find(of.begin(), of.end(), model) == of.end()) {
                of.insert(of.begin(), ModelId{settings::defaultModel(setup_.settings, of.front().value)});
                const auto first = std::find_if(of.begin(), of.end(), [this](const ModelId& m) { return !setup_.control.cannotRun(m); });
                if (first != of.end()) {
                    model = *first;
                    picked = true;
                    notice.clear();
                }
            }
        }
        if (!romsMissing.files.empty()) {
            // Some models run: the start goes on, and says what cannot.
            std::vector<std::string> files, cannot, why;
            for (const auto& f : romsMissing.files) files.push_back(f.fileName);
            for (const auto& d : cat.models())   // what the files keep from running
                if (setup_.control.hostDraws(d.model) && !setup_.control.runnable(d.model)) {
                    cannot.push_back(d.model.value);
                    why.push_back(*setup_.control.cannotRun(d.model));
                }
            c.appLog().warn("ROM files missing or bad: " + listText(files) +
                            (cannot.empty() ? std::string("; every model can run")
                                            : "; they keep the " + listText(cannot) + " from running") +
                            ". The " + model.value + " starts.");
            // Why a model cannot run, then which starts; a file no model needs only names itself.
            if (notice.empty() && cannot.empty())
                notice = listText(files) + (files.size() == 1 ? " is" : " are") + " missing or bad; every model can run.";
            else if (notice.empty()) {
                for (const auto& w : why) notice += w + " ";
                notice += "The " + model.value + " starts.";
            }
        }
        if (!notice.empty()) c.notice(notice);
        started_ = true;
        keepLastModel_ = !picked && model != wanted;
        return StartOperation{[this, model, preset](OperationContext& o) {
            return buildFor(o, model, preset, BuildOrigin::Start);
        }};
    });

    // Model switch: ends a running operation.
    setup.command(
        kModelCommand,
        [this, &cat](const Value& args, SessionContext& c) -> CommandOutcome {
            const std::string name = sessions::textArg(args, "name");
            const machine::MachineDescriptor* model = machine::modelNamed(cat, name);
            if (!model) return Refused{"There is no model \"" + name + "\"."};
            if (auto why = setup_.control.cannotRun(model->model)) return Refused{std::move(*why)};   // before any build
            if (const Machine* m = c.machine(); m && m->model() == model->model) return Done{};   // nothing happens
            return StartOperation{[this, m = model->model](OperationContext& o) {
                return buildFor(o, m, std::string(), BuildOrigin::ModelSwitch);
            }};
        },
        /*endsRunningOperation=*/true);

    // Variant switch.
    setup.command(kVariantCommand, [this](const Value& args, SessionContext& c) -> CommandOutcome {
        if (c.busy()) return anotherRuns();   // refused while one runs, even where it would be Done
        const Machine* m = c.machine();
        if (!m) return Refused{sessions::kNoMachine};
        const std::string name = sessions::textArg(args, "name");
        const auto v = machine::variantNamed(m->descriptor().variants, name);
        if (!v) return Refused{"The " + m->model().value + " has no variant \"" + name + "\"."};
        if (auto why = setup_.control.cannotRun(m->model(), v)) return Refused{std::move(*why)};
        if (m->variant() == v) return Done{};   // nothing happens
        return StartOperation{[this, chosen = *v](OperationContext& o) { return switchVariant(o, chosen); }};
    });

    // Attach and replace: attaching what is plugged in already is Done and
    // changes nothing; to a full place that takes one it is a replace.
    setup.command(kAttachCommand, [this, &cat](const Value& args, SessionContext& c) -> CommandOutcome {
        if (c.busy()) return anotherRuns();
        const Machine* m = c.machine();
        if (!m) return Refused{sessions::kNoMachine};
        const PlacePath place = placeFrom(sessions::textArg(args, "place"));
        // Names in any case; the catalogue's spelling; an unknown name as written, which the machine refuses.
        std::string written = sessions::textArg(args, "peripheral");
        if (const std::string file = sessions::textArg(args, "file"); !file.empty()) {   // a peripheral in a file of its own
            ProductMachines::FromFile f = setup_.control.product().peripheralFromFile(file);
            if (!f.id) return Refused{std::move(f.problem)};
            written = f.id->value;
        }
        const machine::PeripheralDescriptor* d = machine::peripheralNamed(cat, written);
        const machine::PeripheralId id = d ? d->id : machine::PeripheralId{written};
        std::optional<VariantId> variant;
        if (const std::string v = sessions::textArg(args, "variant"); !v.empty()) {
            variant = d ? machine::variantNamed(d->variants, v) : std::nullopt;
            if (!variant) variant = VariantId{v};   // the machine refuses it, with its reason
        }
        const machine::Plugged plugged = m->plugged();
        const auto there = entriesAt(plugged, place);
        const std::optional<VariantId> resolved = variant ? variant : (d ? d->defaultVariant : std::nullopt);
        for (const machine::PlugEntry* e : there)
            if (e->peripheral == id && e->variant == resolved) return Done{};   // the same again
        PlugChange ch;
        ch.place = place;
        ch.request = setup_.control.requestFor(place, id, variant);
        ch.kind = !there.empty() && takesAtOnce(*m, plugged, cat, place) == 1 ? PlugChange::Kind::Replace
                                                                              : PlugChange::Kind::Attach;
        if (auto refused = setup_.control.check(*m, ch)) return Refused{refused->reason};
        return StartOperation{[this, ch](OperationContext& o) { return changePlug(o, ch); }};
    });

    // Detach: an empty place is Done and changes nothing.
    setup.command(kDetachCommand, [this](const Value& args, SessionContext& c) -> CommandOutcome {
        if (c.busy()) return anotherRuns();
        const Machine* m = c.machine();
        if (!m) return Refused{sessions::kNoMachine};
        PlugChange ch;
        ch.kind = PlugChange::Kind::Detach;
        ch.place = placeFrom(sessions::textArg(args, "place"));
        if (entriesAt(m->plugged(), ch.place).empty()) return Done{};
        return StartOperation{[this, ch](OperationContext& o) { return changePlug(o, ch); }};
    });

    // Reset, Cold boot (end a running operation), power cycle.
    auto restartCommand = [this](Restart what, bool ends) {
        return [this, what, ends](const Value&, SessionContext& c) -> CommandOutcome {
            if (!ends && c.busy()) return anotherRuns();
            if (!c.machine()) return Refused{sessions::kNoMachine};
            return StartOperation{[this, what](OperationContext& o) { return restart(o, what); }};
        };
    };
    setup.command(kResetCommand, restartCommand(Restart::Reset, true), /*endsRunningOperation=*/true);
    setup.command(kColdBootCommand, restartCommand(Restart::ColdBoot, true), /*endsRunningOperation=*/true);
    setup.command(kPowerCycleCommand, restartCommand(Restart::PowerCycle, false));
}

} // namespace calcu::startup
