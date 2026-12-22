#include "presets/PresetsPart.hpp"
#include "files/Files.hpp"
#include "formats/Flow.hpp"
#include "machine/Idle.hpp"
#include "presets/IdleWatch.hpp"
#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"
#include "sessions/MachineSession.hpp"
#include <algorithm>
#include <memory>

namespace calcu::presets {

using sessions::CommandOutcome;
using sessions::Done;
using sessions::OperationContext;
using sessions::OperationResult;
using sessions::Refused;
using sessions::SessionContext;
using sessions::StartOperation;
using sessions::Task;
using sessions::Value;

sessions::Value PresetListReply::toValue() const {
    Value::Array a;
    for (const auto& e : entries) {
        Value::Array files, models, shownFor;
        for (const auto& m : e.shownFor) shownFor.push_back(Value(m.value));
        for (const auto& m : e.models) models.push_back(Value(m.value));
        for (const auto& f : e.files) files.push_back(Value(f));
        a.push_back(Value::object({{"bundlePath", e.bundlePath},
                                   {"models", Value(std::move(models))},
                                   {"name", e.name},
                                   {"description", e.description},
                                   {"kind", e.kind == PresetListEntry::Kind::Startup ? "startup" : "example"},
                                   {"group", e.group},
                                   {"files", Value(std::move(files))},
                                   {"shownFor", Value(std::move(shownFor))}}));
    }
    return Value::object({{"entries", Value(std::move(a))}, {"cacheFolder", cacheFolder}});
}

startup::PresetTarget runningTarget(SessionContext& c) {
    const machine::Machine* m = c.machine();
    return m ? startup::PresetTarget{m->model(), m->variant()} : startup::PresetTarget{};
}

namespace {
// The model a preset is read for; none without a machine.
const machine::ModelId* modelIn(const startup::PresetTarget& t) { return t.model.value.empty() ? nullptr : &t.model; }
} // namespace

PresetsPart::PresetsPart(PresetsSetup s) : setup_(std::move(s)) {
    addLibraryKeywords(vocabulary_);
    if (setup_.rules) setup_.rules->addKeywords(vocabulary_);
}

ReadSetup PresetsPart::readSetup() const {
    return ReadSetup{vocabulary_, *setup_.rules, *setup_.catalogue, setup_.typing ? &setup_.typing->product() : nullptr};
}

EngineDeps& PresetsPart::deps() {
    deps_.control = setup_.control;
    deps_.typing = setup_.typing;
    deps_.screenshotFolder = setup_.screenshotFolder;
    deps_.elapsed = &elapsed_;
    return deps_;
}

std::unique_ptr<PresetSource> PresetsPart::sourceOf(const Value& args) const {
    if (const Value* content = args.find("content"); content && content->string()) {   // content without a folder
        std::string name = sessions::textArg(args, "name");
        if (name.empty()) name = "the preset";
        return contentSource(*content->string(), std::move(name), setup_.home);
    }
    if (sessions::flagArg(args, "upload"))   // chosen with its files, without a folder of its own
        return uploadSource(files::toPath(sessions::textArg(args, "ref")), setup_.home,
                            setup_.cacheFolder ? std::optional(files::toPath(*setup_.cacheFolder)) : std::nullopt);
    return sourceFor(sessions::textArg(args, "ref"), setup_.bundle, setup_.home, setup_.cacheFolder);
}

Task<OperationResult> PresetsPart::runLoad(OperationContext& op, std::shared_ptr<const LoadPlan> plan, LoadOptions o) {
    regularDue_ = true;
    const LoadOutcome out = co_await carryOut(op, std::move(plan), o, deps());
    co_return OperationResult{out.kind == LoadOutcome::Kind::Done, out.message};
}

std::variant<std::shared_ptr<const LoadPlan>, std::string> PresetsPart::readFor(
    const std::string& ref, const startup::PresetTarget& target, const SourceModules& modules) const {
    const auto source = sourceFor(ref, setup_.bundle, setup_.home, setup_.cacheFolder);
    auto read = readPreset(*source, readSetup(), modelIn(target));
    if (auto* e = std::get_if<ReadError>(&read)) return e->message;
    LoadPlan plan = std::get<LoadPlan>(std::move(read));
    if (target.startup && plan.model != target.model) return source->name() + " is a preset for the " + plan.model.value;
    if (!plan.variant && (target.startup || plan.byFamily)) plan.variant = target.variant;
    if (!modules.empty()) {   // the source's, not the preset's
        auto places = placesFor(plan.model, modules);
        if (auto* why = std::get_if<std::string>(&places)) return *why;
        putInPlace(plan.places, std::get<0>(std::move(places)), [](PlaceRequest& p) -> auto& { return p.request; },
                   [&](machine::PeripheralRequest r) { return PlaceRequest{std::move(r), plan.modelLine}; });
    }
    return std::make_shared<const LoadPlan>(std::move(plan));
}

std::vector<machine::ModelId> PresetsPart::modelsOf(const std::string& ref) const {
    const auto header = readHeader(*sourceFor(ref, setup_.bundle, setup_.home, setup_.cacheFolder), *setup_.rules,
                                   *setup_.catalogue);
    const auto* h = std::get_if<PresetHeader>(&header);
    return h ? h->models : std::vector<machine::ModelId>{};
}

SourcePlaces PresetsPart::placesFor(const machine::ModelId& model, const SourceModules& modules) const {
    if (modules.empty() || !setup_.rules) return std::vector<machine::PeripheralRequest>{};
    return placesOfSource(modules, setup_.rules->productName(), model, setup_.rules->forModel(model).sourceSlots(),
                          *setup_.catalogue);
}

std::optional<std::string> PresetsPart::checkStartup(const std::string& ref, const machine::ModelId& model) const {
    auto read = readFor(ref, {model, std::nullopt, true});
    if (auto* why = std::get_if<std::string>(&read)) return *why;
    return std::nullopt;
}

Task<startup::PresetLoad> PresetsPart::load(std::string ref, startup::PresetTarget target, startup::MachineControl&,
                                            OperationContext& op) {
    using startup::PresetLoad;
    auto read = readFor(ref, target);
    if (auto* why = std::get_if<std::string>(&read)) co_return PresetLoad{PresetLoad::Outcome::CannotLoad, *why};
    const std::shared_ptr<const LoadPlan> plan = std::get<std::shared_ptr<const LoadPlan>>(std::move(read));
    const LoadOptions options{false, true};
    regularDue_ = true;
    const LoadOutcome out = co_await carryOut(op, plan, options, deps());
    switch (out.kind) {
    case LoadOutcome::Kind::NotBuilt: co_return PresetLoad{PresetLoad::Outcome::CannotLoad, out.message};
    case LoadOutcome::Kind::Failed: co_return PresetLoad{PresetLoad::Outcome::FailedWhileRunning, out.message};
    case LoadOutcome::Kind::Done: break;
    }
    co_return PresetLoad{};
}

Task<OperationResult> PresetsPart::loadWithin(OperationContext& op, std::string ref, bool buildOnly,
                                             startup::PresetTarget target, SourceModules modules) {
    auto read = readFor(ref, target, modules);
    if (auto* why = std::get_if<std::string>(&read)) co_return OperationResult{false, *why};
    const std::shared_ptr<const LoadPlan> plan = std::get<std::shared_ptr<const LoadPlan>>(std::move(read));
    const LoadOptions options{buildOnly, false};
    OperationResult r = co_await runLoad(op, plan, options);
    co_return r;
}

namespace {

Task<OperationResult> runItem(OperationContext& op, std::shared_ptr<Item> item, ModelRules* rules, EngineDeps* deps) {
    RunContext run(op, nullptr, *rules, *deps);
    if (item->needsRunningMachine()) {
        const bool runs = co_await run.untilRunning();
        if (!runs) co_return OperationResult{false, "The machine is paused."};
    }
    const ItemResult r = co_await item->carryOut(run);
    co_return OperationResult{r.ok, r.reason};
}

Task<OperationResult> waitIdle(OperationContext& op, IdleRule rule, bool finished) {
    const machine::Machine* m = op.session().machine();
    if (!m) co_return OperationResult{false, sessions::kNoMachine};
    const machine::Ticks hour = static_cast<machine::Ticks>(m->descriptor().tickRate) * 3600;
    IdleWatch watch(std::move(rule));
    // No ?: around co_await: GCC 13 ends in an internal compiler error on it.
    IdleOutcome w;
    if (finished) w = co_await watch.waitFinished(op, hour);
    else w = co_await watch.wait(op, hour);
    if (w.noMachine) co_return OperationResult{false, sessions::kNoMachine};
    if (w.paused) co_return OperationResult{false, "The machine is paused."};
    co_return OperationResult{};
}

} // namespace

CommandOutcome PresetsPart::loadPreset(const Value& args, SessionContext& c) {
    readRefusal_ = false;
    if (c.busy()) return Refused{sessions::kAnotherOperationRuns};
    const auto source = sourceOf(args);
    const startup::PresetTarget running = runningTarget(c);
    auto read = readPreset(*source, readSetup(), modelIn(running));
    if (auto* e = std::get_if<ReadError>(&read)) {
        readRefusal_ = true;
        c.appLog().warn("The preset " + source->name() + " was not loaded: " + e->message);
        return Refused{e->message};
    }
    LoadPlan checked = std::get<LoadPlan>(std::move(read));
    if (checked.byFamily) checked.variant = running.variant;
    auto plan = std::make_shared<const LoadPlan>(std::move(checked));
    const LoadOptions o{sessions::flagArg(args, "buildOnly")};
    return StartOperation{[this, plan, o](OperationContext& op) { return runLoad(op, plan, o); }};
}

void PresetsPart::attach(sessions::SessionSetup& s) {
    for (const auto& d : vocabulary_.duplicates())
        s.context().appLog().warn("The preset keyword " + d + " was added twice; the second is not used.");

    // Read and checked whole before the operation starts, after the busy
    // check: a refused preset never shows busy.
    s.command(kLoadPresetCommand, [this](const Value& args, SessionContext& c) -> CommandOutcome {
        CommandOutcome o = loadPreset(args, c);
        if (auto* r = std::get_if<Refused>(&o); r && readRefusal_) c.notice(r->reason);
        return o;
    });

    // One step against the running machine (the harness commands: a command
    // and a step have one reader and one meaning).
    s.command(kRunStepCommand, [this](const Value& args, SessionContext& c) -> CommandOutcome {
        if (c.busy()) return Refused{sessions::kAnotherOperationRuns};
        machine::Machine* m = c.machine();
        if (!m) return Refused{sessions::kNoMachine};
        const std::string verb = sessions::textArg(args, "verb");
        const std::string text = sessions::textArg(args, "value");
        formats::YamlNode node;
        const StepDef* def = vocabulary_.step(verb);
        if (def && def->value == StepDef::Value::Raw) {
            node.type = text.empty() ? formats::YamlNode::Type::Null : formats::YamlNode::Type::Scalar;
            node.scalar = text;
            node.rawLine = true;
        } else {
            std::string error;
            if (!formats::parseValue(text, &node, &error)) return Refused{error};
        }
        node.line = 1;
        std::string error;
        std::unique_ptr<Item> read = readStep(verb, node, readSetup(), *m, &error);
        if (!read) return Refused{error};
        std::shared_ptr<Item> item(std::move(read));
        ModelRules* rules = &setup_.rules->forModel(m->model());
        if (!item->needsRunningMachine() && item->after() == After::TakenEffect) {   // done at once, with its result
            OperationContext op(c);
            RunContext run(op, nullptr, *rules, deps());
            const ItemResult r = sessions::runToCompletion(item->carryOut(run));
            if (!r.ok) return Refused{r.reason};
            if (r.result.empty()) return Done{};
            return Done{sessions::valuePayload(kStepResultKind, Value::object({{"text", r.result}}))};
        }
        return StartOperation{[this, item, rules](OperationContext& op) { return runItem(op, item, rules, &deps()); }};
    });

    for (const bool finished : {false, true})
        s.command(finished ? kWaitFinishedCommand : kWaitIdleCommand,
                  [this, finished](const Value&, SessionContext& c) -> CommandOutcome {
                      if (c.busy()) return Refused{sessions::kAnotherOperationRuns};
                      const machine::Machine* m = c.machine();
                      if (!m) return Refused{sessions::kNoMachine};
                      IdleRule rule = setup_.rules->forModel(m->model()).idle();
                      return StartOperation{[rule, finished](OperationContext& op) { return waitIdle(op, rule, finished); }};
                  });

    s.request(kIdleStateRequest, [](const Value&, SessionContext& c) {
        const machine::Machine* m = c.machine();
        if (!m) return sessions::replyRefused(std::string(sessions::kNoMachine));
        const machine::IdleState st = machine::idleState(*m);
        Value::Array busy;
        for (const std::string& b : st.busy) busy.emplace_back(b);
        return sessions::replyGiven(sessions::valuePayload(
            kIdleStateKind, Value::object({{"takesKeys", st.takesKeys}, {"waits", st.waits}, {"ended", st.ended},
                                           {"busy", Value(std::move(busy))}})));
    });

    s.request(kCheckPresetRequest, [this](const Value& args, SessionContext& c) {
        const auto source = sourceOf(args);
        const startup::PresetTarget running = runningTarget(c);
        // A preset for another family is read for that family: whether the
        // file is good does not depend on what runs.
        const auto header = readHeader(*source, *setup_.rules, *setup_.catalogue);
        const auto* h = std::get_if<PresetHeader>(&header);
        const bool other = h && std::find(h->models.begin(), h->models.end(), running.model) == h->models.end();
        auto read = readPreset(*source, readSetup(), other ? nullptr : modelIn(running));
        if (auto* e = std::get_if<ReadError>(&read)) return sessions::replyRefused(e->message);
        return sessions::replyGiven(sessions::valuePayload("check-preset", Value::object({{"ok", true}})));
    });

    s.request(kPresetListRequest, [this](const Value&, SessionContext& c) {
        if (!setup_.bundle)
            return sessions::replyRefused("This product bundles no presets of format 2 yet.");
        std::vector<std::string> left;
        auto reply = std::make_shared<PresetListReply>();
        reply->entries = presetList(*setup_.bundle, *setup_.rules, *setup_.catalogue, &left);
        reply->cacheFolder = setup_.cacheFolder.value_or(std::string());
        for (auto& l : left) c.appLog().warn(l);   // the entries left out
        return sessions::replyGiven(std::move(reply));
    });
}

void PresetsPart::operationEnded(SessionContext& c) {
    if (!regularDue_) return;
    regularDue_ = false;
    c.setCommandedSpeed(pacing::Speed::Regular);   // also after a failure
}

} // namespace calcu::presets
