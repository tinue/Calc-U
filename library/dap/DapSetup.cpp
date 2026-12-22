// The set-up of a DAP session: `attach`/`launch`, `restart`,
// `<prefix>/load` and `<prefix>/reset`, each one operation of the app
// session, answered at its end. So the messages that arrive meanwhile
// wait, and the rules of operations hold inside: no breakpoint or
// watch pauses it, a reset is over when the machine stands
// at the reset vector. No host needs a nested event loop for it.
//
// GCC 13: no temporaries inside a co_await expression (named locals).

#include <algorithm>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "dap/DapConfig.hpp"
#include "dap/DapSession.hpp"
#include "debugger/BuildAndLoad.hpp"
#include "debugger/DebuggerPart.hpp"
#include "debugger/Listing.hpp"
#include "debugger/RunControl.hpp"
#include "debugger/TextFields.hpp"
#include "files/Files.hpp"
#include "machine/Machine.hpp"
#include "machine/ProgramMachines.hpp"
#include "presets/PresetsPart.hpp"
#include "sessions/Args.hpp"
#include "sessions/MachineSession.hpp"
#include "settings/Startup.hpp"
#include "startup/StartRom.hpp"
#include "startup/MachineControl.hpp"
#include "typing/TypingPart.hpp"

namespace calcu::dap {

using calcu::debugger::hexDigits;
using calcu::sessions::OperationContext;
using calcu::sessions::OperationResult;
using calcu::sessions::Task;
using calcu::sessions::textsArg;

namespace {

// What a cuasm record (`debugInfo`) says of its source's memory modules:
// the first of each list, the one cuasm assembled for.
calcu::presets::SourceModules sourceModules(const Value& info) {
    calcu::presets::SourceModules m;
    if (const Value* mem = info.find("mem"))
        for (auto [key, into] : {std::pair{"mem", &m.mem}, {"mem1", &m.mem1}, {"mem2", &m.mem2}})
            if (const auto names = textsArg(*mem, key); !names.empty()) *into = names.front();
    return m;
}

// The modules as the source names them: ".mem1 card8k, .mem2 card2k".
std::string moduleText(const calcu::presets::SourceModules& m) {
    std::string out;
    for (const auto& [key, name] : {std::pair{".mem ", &m.mem}, {".mem1 ", &m.mem1}, {".mem2 ", &m.mem2}})
        if (!name->empty()) out += (out.empty() ? "" : ", ") + (key + *name);
    return out;
}

// The file name of a record's first source.
std::string programName(const Value& info) {
    if (const Value* sources = info.find("sources"); sources && sources->elements() && !sources->elements()->empty())
        if (const std::string path = textOf(sources->elements()->front(), "path"); !path.empty())
            return calcu::files::plainFileName(path);
    return "The program";
}

} // namespace

// ── Starting and ending ───────────────────────────────────────────────────

bool DapSession::startOperation(const Value& request, std::string* error) {
    if (!ready(error)) return false;
    if (ctx_.busy()) {   // the part holds messages while one runs; a safety only
        *error = "Another operation is running.";
        return false;
    }
    opRunning_ = true;
    tellStopAtEnd_ = false;
    resumeAtEnd_ = false;
    pendingRequest_ = request;
    const bool started = ctx_.startOperation([this, request](OperationContext& op) { return runRequest(op, request); });
    if (!started) {
        opRunning_ = false;
        pendingRequest_.reset();
        *error = "Another operation is running.";
        return false;
    }
    return true;
}

void DapSession::operationEnded() {
    if (!opRunning_) return;
    opRunning_ = false;
    seenGeneration_ = ctx_.machineSession().generation();   // its builds are no news
    if (pendingRequest_) {   // stopped before its end (a model switch, a Reset of the menu)
        const Value request = std::move(*pendingRequest_);
        pendingRequest_.reset();
        respond(request, false, {}, "The operation was stopped.");
        lastPaused_ = runControl().paused();
        return;
    }
    if (resumeAtEnd_) resume();
    else if (tellStopAtEnd_) noteRunning();   // the pause it left is told (entry)
    else lastPaused_ = runControl().paused();  // the set-up's pause is not told
    if (tellStopAtEnd_) entryPending_ = true;
    poll();
}

Task<OperationResult> DapSession::runRequest(OperationContext& op, Value request) {
    const std::string command = textOf(request, "command");
    const Value* argsPtr = request.find("arguments");
    const Value args = argsPtr && argsPtr->members() ? *argsPtr : Value(Value::Object{});
    std::string error;
    Body body;
    bool ok = true;
    if (command == "attach" || command == "launch") {
        launchArgs_ = args;
        ok = effectiveConfig(args, deps_.presets->readSetup(), deps_.bundle, &attachConfig_, &error);
        if (ok) {
            stopOnEntry_ = boolOf(attachConfig_, "stopOnEntry");
            const Value config = attachConfig_;
            ok = co_await setUp(op, config, &error);
        }
    } else if (command == "restart") {
        // A restart carries the (possibly edited) configuration and reads
        // the project again; `reset: none` is taken as `reset`.
        const Value* again = args.find("arguments");
        if (again && again->members() && !again->members()->empty()) launchArgs_ = *again;
        ok = effectiveConfig(launchArgs_, deps_.presets->readSetup(), deps_.bundle, &attachConfig_, &error);
        if (ok) {
            Value::Object config = membersOf(attachConfig_);
            if (textOf(attachConfig_, "reset", "none") == "none") put(config, "reset", Value("reset"));
            stopOnEntry_ = boolOf(attachConfig_, "stopOnEntry");
            const Value configValue(std::move(config));
            ok = co_await setUp(op, configValue, &error);
            if (ok && stopOnEntry_) tellStopAtEnd_ = true;
            else if (ok) resumeAtEnd_ = true;
        }
    } else if (isProductRequest(command, "load")) {
        // The project may have changed since the attach.
        ok = effectiveConfig(launchArgs_, deps_.presets->readSetup(), deps_.bundle, &attachConfig_, &error);
        const Value* configured = attachConfig_.find("program");
        const bool given = args.find("bin") || args.find("debugInfo");
        if (ok && (given || (configured && configured->members()))) {
            const Value program = given ? args : *configured;
            ok = co_await buildAndLoad(op, program, /*startCommand=*/nullptr, &body, &error);
        } else if (ok) {
            // No program (a ROM project): the set-up again, then as at
            // configurationDone.
            stopOnEntry_ = boolOf(attachConfig_, "stopOnEntry");
            const Value config = attachConfig_;
            ok = co_await setUp(op, config, &error);
            if (ok && stopOnEntry_) tellStopAtEnd_ = true;
            else if (ok) resumeAtEnd_ = true;
        }
    } else if (isProductRequest(command, "reset")) {
        const bool all = textOf(args, "kind") == "allReset";
        ok = resetBare(all, &error);
        if (ok && boolOf(args, "stop", true)) tellStopAtEnd_ = true;
        else if (ok) resumeAtEnd_ = true;
    }
    pendingRequest_.reset();
    respond(request, ok, std::move(body), error);
    co_return OperationResult{};
}

// ── The set-up ────────────────────────────────────────────────────────────

void DapSession::bindStatic(const Value& v, bool isListing) {
    Value item = v;
    if (v.string()) item = Value::object({{"path", v}});
    const std::string path = textOf(item, "path");
    calcu::debugger::Listing listing;
    std::vector<std::string> warnings;
    const bool ok = isListing ? calcu::debugger::loadListingWithSymbols(path, {}, &listing, &warnings)
                              : calcu::debugger::loadListingWithSymbols({}, {path}, &listing, &warnings);
    for (const std::string& w : warnings) output(w, ok ? "console" : "important");
    const calcu::debugger::attach::Tables& keys = deps_.product->keys(runningModel());
    if (!ok) return;
    const int thread = threadForCpu(textOf(item, "cpu"));
    const calcu::debugger::Qualifier key = qualifierOf(item, isListing ? keys.listing : keys.symbol);
    // A qualifier that can never hold for its code is told, not bound.
    if (const DapTargets t = targets(); t.valid() && key.any())
        for (const calcu::debugger::ListingLine& l : listing.lines)
            if (const std::string why = key.refusedAt(t.target(thread), l.addr); !why.empty()) {
                output(path + ": " + why, "important");
                return;
            }
    map_.addStatic(thread, std::move(listing), key, path);
}

Task<bool> DapSession::setUp(OperationContext& op, Value config, std::string* error) {
    const calcu::debugger::attach::Tables& keys = deps_.product->keys(modelFor(config));
    if (!checkAttach(config, keys.block, keys, error)) co_return false;
    calcu::debugger::RunControl& rc = runControl();
    const bool bootDebug = config.find("boot") != nullptr;
    const std::string preset = textOf(config, "preset");
    const Value* programPtr = config.find("program");
    const bool hasProgram = programPtr && programPtr->members() && !programPtr->members()->empty();
    const std::string command = textOf(config, "command");
    // `boot: debug` takes no program or command.
    if (bootDebug && (hasProgram || !command.empty())) {
        *error = "\"boot\": \"debug\" runs the boot under the debugger; it takes no \"program\" or \"command\"";
        co_return false;
    }
    // A preset builds the machine; with a program, the clean start of Build
    // & Load takes it instead. `boot: debug` builds only, paused before the
    // first instruction.
    if (!preset.empty() && !hasProgram) {
        if (bootDebug) rc.pauseAtStart();
        const calcu::startup::PresetTarget target = presetTarget(config);
        const OperationResult r = co_await deps_.presets->loadWithin(op, preset, bootDebug, target);
        if (!r.ok) {
            *error = "Preset failed: " + r.message;
            co_return false;
        }
    }
    // Else the configuration's model, where another runs; a program's clean
    // start builds it itself.
    if (preset.empty() && !hasProgram) {
        bool built = false;
        if (bootDebug) rc.pauseAtStart();
        if (!buildModel(&built, error)) co_return false;
        if (built) calcu::startup::tellStartRom(ctx_, *deps_.control, startRomOf(ctx_.machine()->model()));
        if (built && !bootDebug) co_await deps_.control->untilKeyReady(op);
    }
    if (!ctx_.machine()) {
        *error = "No machine is running";
        co_return false;
    }
    // Reset or Cold boot, standing at the reset vector (resetBare).
    const std::string reset = textOf(config, "reset", "none");
    if (reset == "reset" || reset == "allReset") {
        if (!resetBare(reset == "allReset", error)) co_return false;
    }
    // The listings and symbols of the configuration (the ROM sources follow
    // in rebindListings()).
    clearSources(true);
    forgetAsm();
    inMemory_.reset();   // a program in memory comes again with the configuration's
    const Value* listings = config.find("listings");
    if (listings && listings->elements())
        for (const Value& v : *listings->elements()) bindStatic(v, true);
    const Value* symbols = config.find("symbols");
    if (symbols && symbols->elements())
        for (const Value& v : *symbols->elements()) bindStatic(v, false);
    sendBreakpointChanges(rebindListings());
    for (const auto& b : map_.bindings())
        if (b.stale)
            output(b.name + ": " + std::to_string(b.mismatched) + " of " + std::to_string(b.checked) +
                       " lines don't match memory -- not used for source",
                   "important");
    // Build & Load of the program, else the command.
    std::string startCommand = command;
    if (hasProgram) {
        const Value program = *programPtr;
        startCommand.clear();
        const bool loaded = co_await buildAndLoad(op, program, &startCommand, nullptr, error);
        if (!loaded) co_return false;
    }
    // The session goes on with a paused machine. The command is typed only
    // once it is paused: typed before, its first key would go down in the
    // run to the pause, and a paused machine lets a hold pass in host time,
    // so a client slow to send configurationDone would see that key come up
    // unread.
    co_await pauseNow(op);
    if (!startCommand.empty()) typeCommand(startCommand);   // typed when the machine runs
    co_return true;
}

Task<void> DapSession::pauseNow(OperationContext& /*op*/) {
    calcu::debugger::RunControl& rc = runControl();
    if (rc.paused() || !ctx_.machine()) co_return;
    rc.pause(calcu::debugger::kCpu);
    calcu::sessions::MachineSession& ms = ctx_.machineSession();
    // Machine requests of their own, not OperationContext::run: that one gives
    // the host its call once the machine is paused, which in
    // virtual time would leave the operation unfinished.
    for (int i = 0; i < 1000 && !rc.paused() && ms.machine(); ++i) {
        const calcu::machine::Ticks piece = OperationContext::runPiece(ms.machine()->descriptor().tickRate);
        std::function<std::uint64_t()> call = [&ms, piece]() -> std::uint64_t {
            bool stopped = false;
            return ms.advance(piece, stopped);
        };
        co_await calcu::sessions::request(std::move(call));
    }
}

bool DapSession::resetBare(bool coldBoot, std::string* error) {
    calcu::machine::Machine* m = ctx_.machine();
    if (!m) {
        *error = "No machine is running";
        return false;
    }
    // Without the run to key readiness: a machine standing at its reset
    // vector never reaches key readiness, so the operation would not end.
    // Like any reset otherwise: input and typing dropped; the clocks are set
    // when the operation ends.
    ctx_.machineSession().dropInput();
    deps_.typing->engine().focusLost();
    forgetAsm();
    runControl().pauseAtStart();
    if (coldBoot) m->coldBoot();
    else m->reset();
    ctx_.tellRestarted(coldBoot ? calcu::sessions::Restart::ColdBoot : calcu::sessions::Restart::Reset);
    return true;
}

// ── Build & Load ──────────────────────────────────────────────────────────

calcu::startup::StartRom DapSession::startRomOf(const calcu::machine::ModelId& model) const {
    if (!deps_.settings) return {model, std::nullopt, {}};
    return calcu::startup::startRom(*deps_.control, *deps_.settings, model);
}

bool DapSession::buildModel(bool* built, std::string* error) {
    *built = false;
    const std::string name = textOf(attachConfig_, "model");
    const calcu::machine::Machine* running = ctx_.machine();
    if (name.empty() || (running && running->model().value == name)) return true;
    const calcu::machine::ModelId model{name};
    calcu::startup::MachineControl& control = *deps_.control;
    if (const std::optional<std::string> why = control.cannotRun(model)) {
        *error = "Bad \"model\": " + *why;
        return false;
    }
    calcu::startup::MachinePlan plan = control.product().builtInDefault(model);
    if (const auto rom = startRomOf(model); rom.variant) plan.variant = rom.variant;
    if (const auto refused = control.build(ctx_, std::move(plan), calcu::startup::BuildOrigin::ModelSwitch)) {
        *error = "Bad \"model\": " + refused->reason;
        return false;
    }
    *built = true;
    return true;
}

Task<bool> DapSession::cleanStart(OperationContext& op, std::string* how, std::string* error,
                                  calcu::presets::SourceModules modules) {
    const std::string preset = textOf(attachConfig_, "preset");
    if (!preset.empty()) {
        *how = "preset " + preset;
        const calcu::startup::PresetTarget target = presetTarget(attachConfig_);
        const OperationResult r = co_await deps_.presets->loadWithin(op, preset, false, target, modules);
        if (!r.ok) *error = r.message;
        co_return r.ok;
    }
    bool built = false;
    if (!buildModel(&built, error)) co_return false;
    calcu::machine::Machine* m = ctx_.machine();
    if (!m) {
        *error = "No machine is running";
        co_return false;
    }
    const calcu::machine::ModelId model = m->model();
    const calcu::startup::StartRom rom = startRomOf(model);   // told once, for the machine it ends with
    const std::string startup = deps_.settings ? calcu::settings::startupPreset(*deps_.settings, model.value) : std::string();
    if (!startup.empty()) {
        // The model's startup preset, as the machine control loads it; one
        // for another model is refused.
        *how = "startup preset " + startup;
        const calcu::startup::PresetTarget target{model, rom.variant, true};
        const OperationResult r = co_await deps_.presets->loadWithin(op, startup, false, target, modules);
        if (!r.ok) *error = r.message;
        else calcu::startup::tellStartRom(ctx_, *deps_.control, rom);
        co_return r.ok;
    }
    if (!modules.empty()) {
        // No preset, and the source's modules: the built-in default machine
        // with them, built anew, at key readiness.
        auto places = deps_.presets->placesFor(model, modules);
        if (const std::string* why = std::get_if<std::string>(&places)) {
            *error = *why;
            co_return false;
        }
        calcu::startup::MachineControl& control = *deps_.control;
        calcu::startup::MachinePlan plan = control.product().builtInDefault(model);
        if (rom.variant) plan.variant = rom.variant;
        calcu::presets::putInPlace(plan.peripherals, std::get<0>(std::move(places)), std::identity{}, std::identity{});
        if (const auto refused = control.build(ctx_, std::move(plan), calcu::startup::BuildOrigin::ModelSwitch)) {
            *error = refused->reason;
            co_return false;
        }
        calcu::startup::tellStartRom(ctx_, control, rom);
        *how = "the built-in " + model.value;
        co_await control.untilKeyReady(op);
        co_return true;
    }
    // No preset: the machine as Cold boot leaves it, at key readiness.
    if (built) calcu::startup::tellStartRom(ctx_, *deps_.control, rom);
    *how = "Cold boot (no startup preset for this model)";
    ctx_.machineSession().dropInput();
    m->coldBoot();
    ctx_.tellRestarted(calcu::sessions::Restart::ColdBoot);
    co_await deps_.control->untilKeyReady(op);
    co_return true;
}

Task<bool> DapSession::buildAndLoad(OperationContext& op, Value d, std::string* startCommand, Body* body,
                                    std::string* error) {
    const calcu::machine::ModelId forModel = modelFor(attachConfig_);
    const calcu::debugger::attach::Tables& keys = deps_.product->keys(forModel);
    if (!checkAttach(d, keys.program, keys, error)) co_return false;
    forgetAsm();   // a clean start and a load: the console's writes are not taken back
    if (deps_.product->refuseProgram)
        if (const std::optional<std::string> refused = deps_.product->refuseProgram(forModel, d)) {
            *error = *refused;
            co_return false;
        }
    calcu::debugger::LoadRequest req;
    std::optional<InMemoryProgram> inMemory;
    const Value* info = d.find("debugInfo");
    if (info) {
        // The program and its listing in the request: no file is read.
        inMemory.emplace();
        if (!programInMemory(d, &req, &*inMemory, error)) co_return false;
    } else {
        const std::string bin = textOf(d, "bin");
        if (bin.empty()) {
            *error = "Bad \"bin\": it is missing";
            co_return false;
        }
        req.bin = calcu::debugger::absolutePath(bin);
        if (const std::string listing = textOf(d, "listing"); !listing.empty()) req.listing = calcu::debugger::absolutePath(listing);
        if (const Value* s = d.find("symbols"); s && s->elements())
            for (const Value& p : *s->elements())
                if (p.string()) req.symbols.push_back(calcu::debugger::absolutePath(*p.string()));
        if (const Value* a = d.find("address")) req.hasAddress = numberOf(*a, 0xFFFF, &req.address);
    }
    req.key = qualifierOf(d, keys.program);
    // A number is the entry; text is a symbol of the listing or an address,
    // which the loader resolves once the listing is read.
    if (const Value* entry = d.find("entry")) {
        if (entry->integer() || entry->real()) {
            std::uint32_t e = 0;
            if (!numberOf(*entry, 0xFFFF, &e)) {
                *error = "Bad \"entry\": an address from 0 to &FFFF, or a symbol of the listing";
                co_return false;
            }
            req.hasEntry = true;
            req.entry = std::uint16_t(e);
        } else if (entry->string()) {
            std::string s = *entry->string();
            while (!s.empty() && s.back() == ' ') s.pop_back();
            while (!s.empty() && s.front() == ' ') s.erase(s.begin());
            req.entrySymbol = s;
        }
    }
    const std::string after = textOf(d, "after", "none");   // none by default
    // The memory modules its source names: the clean start plugs them in.
    const calcu::presets::SourceModules modules = info ? sourceModules(*info) : calcu::presets::SourceModules{};
    // A clean machine first, unless the load says otherwise.
    if (boolOf(d, "cleanStart", true)) {
        std::string how, why;
        const bool clean = co_await cleanStart(op, &how, &why, modules);
        if (!clean) {
            *error = "Clean start failed: " + why;
            co_return false;
        }
        output("Clean start: " + how + (modules.empty() ? "" : ", with the source's " + moduleText(modules)));
    }
    calcu::machine::Machine* m = ctx_.machine();
    const DapTargets t = targets();
    if (!m || !t.valid()) {
        *error = "No machine is running";
        co_return false;
    }
    if (!deps_.product->loadProgram) {
        *error = "Load failed: " + deps_.product->name + " loads no program";
        co_return false;
    }
    // The machines the program is for (its source's `.machine`), against the one the clean start gave.
    if (info)
        if (const std::string why = calcu::machine::wrongMachine(programName(*info), textsArg(*info, "machines"), m->model());
            !why.empty()) {
            *error = "Load failed: " + why;
            co_return false;
        }
    // The CPU by its name among the targets of the machine the clean start
    // gave (a preset's model comes with it).
    req.thread = threadForCpu(textOf(d, "cpu"));
    calcu::debugger::LoadResult r = deps_.product->loadProgram(*m, req, map_, t.bankMatch(), t.codePeek());
    if (!r.ok) {
        *error = "Load failed: " + r.error;
        co_return false;
    }
    // A qualifier that can never hold where the code went.
    for (const std::uint16_t at : {r.lo, r.hi})
        if (const std::string why = req.key.refusedAt(t.target(req.thread), at); !why.empty()) {
            if (r.binding) map_.remove(r.binding);
            *error = "Load failed: " + why;
            co_return false;
        }
    // What a later <p>/apply replaces.
    if (inMemory) {
        inMemory->thread = req.thread;
        inMemory->key = req.key;
        inMemory->binding = r.binding;
    }
    inMemory_ = std::move(inMemory);
    // A cuasm program without `.entry` is loaded only: the person starts it
    // as its `.usage` says (a CALL with arguments the debugger cannot know),
    // unless the configuration gives the command.
    const std::string command = textOf(attachConfig_, "command");
    const bool loadOnly = after != "none" && command.empty() && r.program && !r.program->hasEntry;
    if (loadOnly) r.callCommand.clear();
    // Its `.breakpoint`s stop once each, also when the person starts it.
    const std::vector<std::uint16_t> oneShots = r.program ? r.program->breakpoints : std::vector<std::uint16_t>{};
    breakpoints_.setOneShots(req.thread, oneShots, req.key);
    if (!oneShots.empty()) applyBreakpoints();
    if (after != "none" && !loadOnly) {
        if (!command.empty()) r.callCommand = command;
        if (r.callCommand.empty()) {
            r.warnings.push_back("no BASIC command starts this code; load it, then call it from your own code");
        } else {
            if (after == "stopOnEntry") breakpoints_.setEntry(req.thread, r.entry);
            applyBreakpoints();
            // In the set-up the program runs from configurationDone, once
            // the client's breakpoints are set, so that a breakpoint near the
            // entry is not missed: the set-up types the command once the
            // machine is paused. Else it is typed now and runs at the end of
            // this operation.
            if (startCommand) {
                *startCommand = r.callCommand;
            } else {
                typeCommand(r.callCommand);   // typed and entered as the machine runs
                resumeAtEnd_ = true;
            }
        }
    }
    for (const std::string& w : r.warnings) output(w, "important");
    std::string message = "Loaded " + calcu::files::plainFileName(req.bin) + " at " + hexDigits(r.lo, 4) + "-" + hexDigits(r.hi, 4);
    if (!r.callCommand.empty()) message += "; start with " + r.callCommand;
    output(message);
    if (loadOnly) {
        output("No .entry: the debugger does not start it. Start it yourself" +
                   std::string(r.program->usage.empty() ? " (the source gives no .usage)." : ":"),
               "important");
        for (const std::string& line : r.program->usage) output("  " + line, "important");
    }
    for (const std::uint16_t at : oneShots) output("Stops once at " + hexDigits(at, 4) + " (.breakpoint)");
    if (body) {
        body->push_back({"start", Value(memoryReference(req.thread, r.lo))});
        body->push_back({"end", Value(memoryReference(req.thread, r.hi))});
        body->push_back({"entry", Value(memoryReference(req.thread, r.entry))});
        body->push_back({"call", Value(r.callCommand)});
    }
    sendBreakpointChanges(rebindListings());
    co_return true;
}

} // namespace calcu::dap
