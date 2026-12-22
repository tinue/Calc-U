#include "dap/DapSession.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <utility>

#include "debugger/DebuggerPart.hpp"
#include "debugger/Listing.hpp"
#include "debugger/RunControl.hpp"
#include "debugger/RunState.hpp"
#include "debugger/TextFields.hpp"
#include "files/Files.hpp"
#include "machine/Machine.hpp"
#include "machine/Names.hpp"
#include "presets/PresetsPart.hpp"
#include "presets/Reader.hpp"
#include "sessions/MachineSession.hpp"
#include "typing/TypingPart.hpp"

namespace calcu::dap {

namespace {

constexpr int kHistoryFrames = 20;
constexpr int kVarRegisters = 1, kVarFlags = 2, kVarBanks = 3;

int frameThread(int frameId) { return frameId / 1000; }
int frameIndex(int frameId) { return frameId % 1000; }

using calcu::debugger::hexDigits;

std::string hex(std::uint32_t v, int digits) { return "0x" + hexDigits(v, digits); }

// The condition / hit condition / log message every breakpoint kind shares.
void readSpec(const Value& o, BreakpointSpec* spec) {
    spec->condition = textOf(o, "condition");
    spec->hitCondition = textOf(o, "hitCondition");
    spec->logMessage = textOf(o, "logMessage");
}

std::string registerValue(const Register& r) {
    if (r.bits == 1) return std::to_string(r.value);
    return hex(static_cast<std::uint32_t>(r.value), r.bits <= 8 ? 2 : 4);
}

std::string stopReason(calcu::debugger::RunState::Reason r, bool entry, bool entryHit) {
    using R = calcu::debugger::RunState::Reason;
    switch (r) {
    case R::Breakpoint: return entryHit ? "entry" : "breakpoint";
    case R::Watch: return "data breakpoint";
    case R::Step: return "step";
    case R::Entry: return "entry";
    case R::Pause:
    case R::PauseOnStart: return entry ? "entry" : "pause";   // DAP has no reason of its own for a pause-on-start
    }
    return "pause";
}

const Value::Array kNoElements;
const Value::Array& elementsOf(const Value& v, std::string_view key) {
    const Value* m = v.find(key);
    return m && m->elements() ? *m->elements() : kNoElements;
}

} // namespace

std::string memoryReference(int thread, std::uint16_t addr, bool second) {
    return hex(std::uint32_t(addr) | (thread > 1 ? std::uint32_t(thread) << 16 : 0u) | (second ? 0x100000u : 0u), 4);
}

bool parseMemoryReference(const std::string& ref, int* thread, std::uint16_t* addr, bool* second) {
    std::string a = ref;
    while (!a.empty() && std::isspace(static_cast<unsigned char>(a.front()))) a.erase(a.begin());
    while (!a.empty() && std::isspace(static_cast<unsigned char>(a.back()))) a.pop_back();
    if (a.size() < 3 || a[0] != '0' || (a[1] != 'x' && a[1] != 'X')) return false;
    char* end = nullptr;
    const unsigned long long v = std::strtoull(a.c_str() + 2, &end, 16);
    if (!end || *end != '\0' || v > 0x1FFFFF) return false;
    *addr = std::uint16_t(v & 0xFFFF);
    *thread = int((v >> 16) & 0xF);
    if (*thread == 0) *thread = 1;
    *second = (v & 0x100000) != 0;
    return true;
}

DapSession::DapSession(const DapDeps& deps, calcu::sessions::SessionContext& ctx, Host host)
    : deps_(deps), ctx_(ctx), host_(std::move(host)) {
    asm_ = calcu::debugger::MiniAssembler(deps_.debugger ? &deps_.debugger->setup().miniAsm : nullptr);
    symbols_ = [this](const std::string& name, std::int64_t* value) {
        std::uint16_t v = 0;
        if (!map_.symbolValue(name, &v)) return false;
        *value = v;
        return true;
    };
}

DapSession::~DapSession() = default;

// ── Transport ─────────────────────────────────────────────────────────────

void DapSession::respond(const Value& request, bool success, Body body, const std::string& message) {
    Value::Object r;
    r.push_back({"seq", Value(seq_++)});
    r.push_back({"type", Value("response")});
    const Value* rs = request.find("seq");
    r.push_back({"request_seq", rs ? *rs : Value()});
    const Value* cmd = request.find("command");
    r.push_back({"command", cmd ? *cmd : Value()});
    r.push_back({"success", Value(success)});
    if (!body.empty()) r.push_back({"body", Value(std::move(body))});
    if (!success) r.push_back({"message", Value(message)});
    if (host_.send) host_.send(writeJson(Value(std::move(r))));
}

void DapSession::event(const std::string& name, Body body) {
    Value::Object e;
    e.push_back({"seq", Value(seq_++)});
    e.push_back({"type", Value("event")});
    e.push_back({"event", Value(name)});
    if (!body.empty()) e.push_back({"body", Value(std::move(body))});
    if (host_.send) host_.send(writeJson(Value(std::move(e))));
}

void DapSession::output(const std::string& text, const std::string& category) {
    std::string line = text;
    if (line.empty() || line.back() != '\n') line += '\n';
    event("output", Body{{"category", Value(category)}, {"output", Value(std::move(line))}});
}

void DapSession::sendBreakpointChanges(const std::vector<BreakpointStatus>& changed) {
    for (const auto& st : changed) event("breakpoint", Body{{"reason", Value("changed")}, {"breakpoint", statusObject(st)}});
}

// ── Dispatch ──────────────────────────────────────────────────────────────

void DapSession::handle(const Value& request) {
    if (textOf(request, "type") != "request") return;
    const std::string command = textOf(request, "command");
    const Value* argsPtr = request.find("arguments");
    const Value args = argsPtr && argsPtr->members() ? *argsPtr : Value(Value::Object{});
    Body body;
    std::string error;
    if (command == "attach" || command == "launch" || command == "restart" || isProductRequest(command, "load") ||
        isProductRequest(command, "reset")) {
        if (startOperation(request, &error)) return;   // answered at its end
        respond(request, false, {}, error);
        return;
    }
    if (command == "initialize") initialize(&body, &error);
    else if (command == "configurationDone") configurationDone(&error);
    else if (command == "disconnect") end();
    else if (command == "threads") threads(&body, &error);
    else if (command == "stackTrace") stackTrace(args, &body, &error);
    else if (command == "scopes") scopes(args, &body, &error);
    else if (command == "variables") variables(args, &body, &error);
    else if (command == "setVariable") setVariable(args, &body, &error);
    else if (command == "setBreakpoints") setBreakpoints(args, &body, &error);
    else if (command == "setFunctionBreakpoints") setFunctionBreakpoints(args, &body, &error);
    else if (command == "setInstructionBreakpoints") setInstructionBreakpoints(args, &body, &error);
    else if (command == "dataBreakpointInfo") dataBreakpointInfo(args, &body, &error);
    else if (command == "setDataBreakpoints") setDataBreakpoints(args, &body, &error);
    else if (command == "setExceptionBreakpoints") body.push_back({"breakpoints", Value(Value::Array{})});
    else if (command == "continue") continueRequest(&body, &error);
    else if (command == "pause") pause(&error);
    else if (command == "next") step(args, StepKind::Over, &error);
    else if (command == "stepIn") step(args, StepKind::In, &error);
    else if (command == "stepOut") step(args, StepKind::Out, &error);
    else if (command == "disassemble") disassemble(args, &body, &error);
    else if (command == "readMemory") readMemory(args, &body, &error);
    else if (command == "writeMemory") writeMemory(args, &body, &error);
    else if (command == "evaluate") evaluate(args, &body, &error);
    else if (command == "source") source(args, &body, &error);
    else if (isProductRequest(command, "display-text")) displayText(&body, &error);
    else if (isProductRequest(command, "apply")) apply(args, &body, &error);
    else if (isProductRequest(command, "quit")) end();
    else error = "Unsupported request '" + command + "'";
    respond(request, error.empty(), std::move(body), error);

    if (command == "initialize" && error.empty()) {
        event("initialized");
        // Who answers, so that a client can tell an app too old for it.
        event(prefixOf(args) + "/hello",
              Body{{"product", Value(deps_.product->name)},
                   {"version", Value(deps_.product->version)},
                   {"dapVersion", Value(kDapVersion)},
                   {"presetFormat", Value(calcu::presets::kPresetFormat)}});
    }
    if (command == "disconnect") {
        closing_ = true;
        if (host_.dropClient) host_.dropClient();
    }
    // Scripted runs (tools/dap_smoke.py) end the program this way: a normal
    // quit, so macOS does not take it for a crash.
    if (isProductRequest(command, "quit")) {
        closing_ = true;
        if (host_.quitProgram) host_.quitProgram();
    }
}

calcu::debugger::RunControl& DapSession::runControl() const { return deps_.debugger->runControl(); }

bool DapSession::isProductRequest(const std::string& command, std::string_view name) const {
    const std::size_t slash = command.find('/');
    if (slash == std::string::npos || std::string_view(command).substr(slash + 1) != name) return false;
    const std::string prefix = command.substr(0, slash);
    const std::vector<std::string>& aliases = deps_.product->prefixAliases;
    return prefix == deps_.product->prefix || std::find(aliases.begin(), aliases.end(), prefix) != aliases.end();
}

const std::string& DapSession::prefixOf(const Value& initializeArgs) const {
    const std::string adapter = textOf(initializeArgs, "adapterID");
    for (const std::string& alias : deps_.product->prefixAliases)
        if (alias == adapter) return alias;
    return deps_.product->prefix;
}

calcu::machine::ModelId DapSession::runningModel() const {
    const calcu::machine::Machine* m = ctx_.machine();
    return m ? m->model() : calcu::machine::ModelId{};
}

calcu::machine::ModelId DapSession::modelFor(const Value& config) const {
    if (const std::string preset = textOf(config, "preset"); !preset.empty()) {
        // One that cannot be read is refused where it is loaded; one for a
        // family is for the model it is loaded for.
        const auto models = deps_.presets->modelsOf(preset);
        const calcu::machine::ModelId target = presetTarget(config).model;
        if (!models.empty())
            return std::find(models.begin(), models.end(), target) != models.end() ? target : models.front();
        return runningModel();
    }
    if (const std::string model = textOf(config, "model"); !model.empty()) return calcu::machine::ModelId{model};
    return runningModel();
}

calcu::startup::PresetTarget DapSession::presetTarget(const Value& config) const {
    const calcu::startup::PresetTarget running = calcu::presets::runningTarget(ctx_);
    const calcu::machine::MachineDescriptor* named =
        calcu::machine::modelNamed(deps_.control->product().catalogue(), textOf(config, "model"));
    return named && named->model != running.model ? calcu::startup::PresetTarget{named->model} : running;
}

DapTargets DapSession::targets() const {
    calcu::machine::Machine* m = ctx_.machine();
    return DapTargets(m ? m->debugging() : nullptr);
}

bool DapSession::ready(std::string* error) const {
    if (active_ && targets().valid()) return true;
    *error = "No machine is running";
    return false;
}

int DapSession::threadOf(const Value& args) const {
    const int t = static_cast<int>(intOf(args, "threadId", 1));
    return t >= 1 ? t : 1;
}

int DapSession::threadForCpu(const std::string& cpu) const {
    const std::string c = calcu::machine::lowerAscii(cpu);
    for (const auto& [name, id] : deps_.product->cpus)
        if (name == c)
            if (const int thread = targets().threadNamed(id)) return thread;
    return 1;
}

void DapSession::applyBreakpoints() {
    breakpoints_.apply(runControl().table(), targets(), symbols_);
}

std::vector<BreakpointStatus> DapSession::rebindListings() {
    const DapTargets t = targets();
    if (!t.valid()) return {};
    if (romGeneration_ != ctx_.machineSession().generation()) bindRomSources();
    // A binding checked by line never goes stale: its lookups check each line.
    const calcu::debugger::BankMatch match = t.bankMatch();
    const calcu::debugger::CodePeek peek = t.codePeek();
    for (const auto& b : map_.bindings())
        if (!b.checkLines) map_.verify(b.id, match, peek);
    auto changed = breakpoints_.reresolve(map_);
    applyBreakpoints();
    return changed;
}

void DapSession::typeCommand(const std::string& line) {
    deps_.typing->engine().typeText(line, /*enter=*/true, /*refuseUnknown=*/false, calcu::typing::Origin::Typed);
}

void DapSession::resume() {
    noteRunning();
    runControl().resume();
}

void DapSession::pauseMachine(bool entry) {
    noteRunning();
    entryPending_ = entry;
    runControl().pause(calcu::debugger::kCpu);
}

bool DapSession::wantsTime() const {
    if (!active_ || ended_) return false;
    return opRunning_ || !runControl().paused();
}

// ── Events ────────────────────────────────────────────────────────────────

void DapSession::machineChanged() {
    if (!active_ || ended_) return;
    const std::uint64_t generation = ctx_.machineSession().generation();
    if (generation == seenGeneration_) return;   // told late (virtual time) of a build the set-up made
    seenGeneration_ = generation;
    if (opRunning_) return;   // the set-up binds the listings itself
    replacedPending_ = true;
}

void DapSession::poll() {
    if (!active_ || ended_) return;
    if (replacedPending_ && !ctx_.busy() && ctx_.machine()) {
        replacedPending_ = false;
        forgetAsm();
        sendBreakpointChanges(rebindListings());
        event("invalidated", Body{{"areas", Value(Value::Array{Value("all")})}});
        output("The machine was rebuilt; breakpoints re-applied.");
    }
    for (std::string& line : breakpoints_.takeOutput()) output(line);
    if (opRunning_) return;   // the pauses of the set-up are not told
    const calcu::debugger::RunState s = runControl().state();
    if (s.paused && !lastPaused_ && s.reason) {
        Body body;
        body.push_back({"reason", Value(stopReason(*s.reason, entryPending_, breakpoints_.entryHit(s.hits)))});
        int thread = 1;
        const DapTargets t = targets();
        if (t.valid() && s.target)
            for (const auto& th : t.threads())
                if (t.targetId(th.id) == *s.target) thread = th.id;
        body.push_back({"threadId", Value(thread)});
        body.push_back({"allThreadsStopped", Value(true)});
        const std::vector<int> ids = breakpoints_.dapIds(s.hits);
        if (!ids.empty()) {
            Value::Array a;
            for (int id : ids) a.push_back(Value(id));
            body.push_back({"hitBreakpointIds", Value(std::move(a))});
        }
        entryPending_ = false;
        event("stopped", std::move(body));
    }
    lastPaused_ = s.paused;
}

void DapSession::end() {
    if (ended_) return;
    ended_ = true;
    if (active_ && ctx_.machine()) {
        breakpoints_.clear();
        applyBreakpoints();
        if (runControl().paused()) runControl().resume();
    }
    active_ = false;
    clearSources(false);
}

void DapSession::toldToGo() {
    output("Disconnected from the app (Disconnect in its Settings).", "important");
    event("terminated");
}

// ── Session ───────────────────────────────────────────────────────────────

void DapSession::initialize(Body* body, std::string* error) {
    if (!ctx_.machine()) {
        *error = "No machine is running";
        return;
    }
    // A session starts on a paused machine.
    clearSources(false);
    breakpoints_.clear();
    active_ = true;
    seenGeneration_ = ctx_.machineSession().generation();
    applyBreakpoints();
    runControl().pause(calcu::debugger::kCpu);
    lastPaused_ = true;   // the pause of initialize is not told
    *body = Body{
        {"supportsConfigurationDoneRequest", Value(true)},
        {"supportsConditionalBreakpoints", Value(true)},
        {"supportsHitConditionalBreakpoints", Value(true)},
        {"supportsLogPoints", Value(true)},
        {"supportsFunctionBreakpoints", Value(true)},
        {"supportsInstructionBreakpoints", Value(true)},
        {"supportsDataBreakpoints", Value(true)},
        {"supportsDisassembleRequest", Value(true)},
        {"supportsSteppingGranularity", Value(true)},
        {"supportsReadMemoryRequest", Value(true)},
        {"supportsWriteMemoryRequest", Value(true)},
        {"supportsSetVariable", Value(true)},
        {"supportsEvaluateForHovers", Value(true)},
        {"supportsValueFormattingOptions", Value(false)},
        {"supportsRestartRequest", Value(true)},
    };
}

void DapSession::configurationDone(std::string* error) {
    if (!ready(error)) return;
    if (stopOnEntry_) pauseMachine(/*entry=*/true);
    else resume();
}

// ── Threads, frames, variables ────────────────────────────────────────────

void DapSession::threads(Body* body, std::string* error) {
    if (!ready(error)) return;
    const DapTargets t = targets();
    Value::Array list;
    const auto all = t.threads();
    for (const Thread& th : all) {
        std::string name = th.name;
        if (all.size() > 1 && th.id == t.busOwner()) name += " [bus]";
        list.push_back(Value::object({{"id", Value(th.id)}, {"name", Value(name)}}));
    }
    body->push_back({"threads", Value(std::move(list))});
}

std::string DapSession::instructionText(int thread, std::uint16_t pc) const {
    return targets().decode(thread, pc, namer(thread)).text;
}

std::function<std::string(std::uint16_t)> DapSession::namer(int thread) const {
    return [this, thread, match = targets().bankMatch()](std::uint16_t a) { return map_.symbolAt(thread, a, match); };
}

bool DapSession::memoryArgs(const Value& args, int* thread, std::uint16_t* addr, bool* second, std::string* error) const {
    if (!parseMemoryReference(textOf(args, "memoryReference"), thread, addr, second)) {
        *error = "Bad memory reference";
        return false;
    }
    *addr = std::uint16_t(*addr + intOf(args, "offset", 0));
    return true;
}

void DapSession::stackTrace(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    const DapTargets t = targets();
    const int thread = threadOf(args);
    const int start = static_cast<int>(intOf(args, "startFrame", 0));
    const int levels = static_cast<int>(intOf(args, "levels", 0));
    const std::vector<calcu::machine::HistoryEntry> past = t.history(thread, kHistoryFrames);
    const int total = 1 + int(past.size());
    Value::Array frames;
    const std::function<std::string(std::uint16_t)> symbols = namer(thread);
    const calcu::debugger::BankMatch match = t.bankMatch();
    const calcu::debugger::CodePeek now = t.codePeek();
    for (int i = start; i < total && (levels <= 0 || int(frames.size()) < levels); i++) {
        Value::Object f{{"id", Value(thread * 1000 + i)}, {"column", Value(0)}, {"line", Value(0)}};
        std::uint16_t pc = 0;
        if (i == 0) {
            pc = t.pc(thread);
            put(f, "name", Value(hexDigits(pc, 4) + "  " + instructionText(thread, pc)));
            // Always a source where the code can be read: VS Code shows the
            // first frame that has one, and the history's frames are older.
            calcu::debugger::SourceLocation loc;
            if (frameSource(thread, pc, &loc)) {
                put(f, "source", sourceObject(loc.file));
                put(f, "line", Value(loc.line));
            }
        } else {
            const calcu::machine::HistoryEntry& h = past[std::size_t(i - 1)];
            pc = static_cast<std::uint16_t>(h.address);
            std::string text;
            if (h.interrupt) {
                text = "interrupt at " + hexDigits(pc, 4);
            } else {
                text = hexDigits(pc, 4) + "  " + t.decode(thread, h, symbols).text;
                // The code as it ran: a line of a source checked by line
                // shows where its bytes are those of the instruction.
                const calcu::debugger::CodePeek ran = [&h, now](int th, std::uint16_t a, std::uint8_t* v) {
                    const std::uint16_t i = std::uint16_t(a - h.address);
                    if (i >= h.code.size()) return now(th, a, v);
                    *v = static_cast<std::uint8_t>(h.code[i]);
                    return true;
                };
                calcu::debugger::SourceLocation loc;
                if (map_.lookup(thread, pc, match, &loc, h.code.empty() ? calcu::debugger::CodePeek{} : ran)) {
                    put(f, "source", sourceObject(loc.file));
                    put(f, "line", Value(loc.line));
                }
            }
            put(f, "name", Value(text));
            put(f, "presentationHint", Value("subtle"));
        }
        put(f, "instructionPointerReference", Value(memoryReference(thread, pc)));
        frames.push_back(Value(std::move(f)));
    }
    body->push_back({"stackFrames", Value(std::move(frames))});
    body->push_back({"totalFrames", Value(total)});
}

void DapSession::scopes(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    const int frameId = static_cast<int>(intOf(args, "frameId"));
    Value::Array list;
    list.push_back(Value::object({{"name", Value("Registers")},
                                  {"presentationHint", Value("registers")},
                                  {"variablesReference", Value(frameId * 4 + kVarRegisters)},
                                  {"expensive", Value(false)}}));
    body->push_back({"scopes", Value(std::move(list))});
}

std::vector<Register> DapSession::frameRegisters(int frameId) const {
    const DapTargets t = targets();
    const int thread = frameThread(frameId), index = frameIndex(frameId);
    if (index == 0) return t.registers(thread);
    const std::vector<calcu::machine::HistoryEntry> past = t.history(thread, std::size_t(index));
    if (past.size() < std::size_t(index)) return {};
    return t.registersOf(thread, past.back());
}

Value::Array DapSession::registerVariables(int frameId) const {
    Value::Array list;
    for (const Register& r : frameRegisters(frameId)) {
        Value::Object v{{"name", Value(r.name)}, {"value", Value(registerValue(r))}, {"variablesReference", Value(0)}};
        if (r.bits == 16) put(v, "memoryReference", Value(memoryReference(frameThread(frameId), std::uint16_t(r.value))));
        list.push_back(Value(std::move(v)));
    }
    const Value::Array flags = flagVariables(frameId);
    if (!flags.empty()) {
        std::string summary;
        for (const Value& f : flags) {
            if (!summary.empty()) summary += ' ';
            summary += textOf(f, "name") + textOf(f, "value");
        }
        list.push_back(Value::object({{"name", Value("Flags")},
                                      {"value", Value(summary)},
                                      {"variablesReference", Value(frameId * 4 + kVarFlags)}}));
    }
    // The live frame's bank state, expandable like Flags.
    if (frameIndex(frameId) == 0) {
        std::string parts;
        for (const Value& b : bankVariables(frameId)) {
            if (!parts.empty()) parts += ", ";
            parts += textOf(b, "name").substr(0, 6) + " " + textOf(b, "value");
        }
        list.push_back(Value::object({{"name", Value("Banks")},
                                      {"value", Value(parts)},
                                      {"variablesReference", Value(frameId * 4 + kVarBanks)}}));
    }
    return list;
}

// The flags of the frame's status register, most significant first.
Value::Array DapSession::flagVariables(int frameId) const {
    Value::Array list;
    for (const Register& r : frameRegisters(frameId)) {
        if (r.flags.empty()) continue;
        for (std::size_t i = r.flags.size(); i-- > 0;)
            if (!r.flags[i].empty())
                list.push_back(Value::object({{"name", Value(r.flags[i])},
                                              {"value", Value(std::to_string((r.value >> i) & 1))},
                                              {"variablesReference", Value(0)}}));
        break;
    }
    return list;
}

Value::Array DapSession::bankVariables(int frameId) const {
    Value::Array list;
    for (const calcu::machine::NamedValue& b : targets().memoryState(frameThread(frameId)))
        list.push_back(Value::object({{"name", Value(b.name)}, {"value", Value(b.value)}, {"variablesReference", Value(0)}}));
    return list;
}

void DapSession::variables(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    const int ref = static_cast<int>(intOf(args, "variablesReference"));
    const int frameId = ref / 4;
    Value::Array list;
    switch (ref % 4) {
    case kVarRegisters: list = registerVariables(frameId); break;
    case kVarFlags: list = flagVariables(frameId); break;
    case kVarBanks: list = bankVariables(frameId); break;
    default: break;
    }
    body->push_back({"variables", Value(std::move(list))});
}

calcu::debugger::ExpressionContext DapSession::frameContext(int frameId) const {
    const int thread = std::max(1, frameThread(frameId));
    calcu::debugger::ExpressionContext ctx = targets().expressionContext(thread, symbols_);
    if (frameIndex(frameId) > 0) {
        // A history frame: its own registers first.
        const std::vector<Register> regs = frameRegisters(frameId);
        const auto fallback = ctx.lookup;
        ctx.lookup = [regs, fallback](const std::string& name, std::int64_t* value) {
            for (const auto& r : regs)
                if (calcu::machine::sameIgnoringCase(r.name, name)) {
                    *value = static_cast<std::int64_t>(r.value);
                    return true;
                }
            return fallback(name, value);
        };
    }
    return ctx;
}

void DapSession::setVariable(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    const int ref = static_cast<int>(intOf(args, "variablesReference"));
    const int frameId = ref / 4;
    if (frameIndex(frameId) != 0) {
        *error = "Only the live frame's registers can be changed";
        return;
    }
    const int thread = frameThread(frameId);
    const calcu::debugger::ExpressionResult r = calcu::debugger::evaluate(textOf(args, "value"), frameContext(frameId));
    if (!r.ok) {
        *error = r.error;
        return;
    }
    // A flag's variable is named as the flag; the target takes it as <flag>F.
    std::string name = textOf(args, "name");
    if (ref % 4 == kVarFlags) name += "F";
    const DapTargets t = targets();
    if (ref % 4 == kVarBanks || !t.writeRegister(thread, name, static_cast<std::uint64_t>(r.value))) {
        *error = "Can't set " + textOf(args, "name");
        return;
    }
    // The value as the register holds it now (a flag as 0/1).
    std::uint64_t now = 0;
    t.readRegister(thread, name, &now);
    Register reg{name, now, ref % 4 == kVarFlags ? 1 : 8, {}};
    for (const auto& x : t.registers(thread))
        if (calcu::machine::sameIgnoringCase(x.name, name)) reg.bits = x.bits;
    body->push_back({"value", Value(registerValue(reg))});
}

// ── Breakpoints ───────────────────────────────────────────────────────────

Value DapSession::statusObject(const BreakpointStatus& st) const {
    Value::Object o{{"id", Value(st.id)}, {"verified", Value(st.verified)}};
    if (st.line > 0) put(o, "line", Value(st.line));
    if (!st.message.empty()) put(o, "message", Value(st.message));
    if (st.hasAddress) put(o, "instructionReference", Value(memoryReference(st.thread, st.addr)));
    return Value(std::move(o));
}

void DapSession::setBreakpoints(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    const Value* source = args.find("source");
    const std::string key = source ? sourceKey(*source) : std::string();
    std::vector<DapBreakpoints::SourceRequest> requests;
    for (const Value& o : elementsOf(args, "breakpoints")) {
        DapBreakpoints::SourceRequest r;
        r.line = static_cast<int>(intOf(o, "line"));
        readSpec(o, &r);
        requests.push_back(r);
    }
    const auto statuses = breakpoints_.setSource(key, requests, map_);
    applyBreakpoints();
    Value::Array list;
    for (const auto& st : statuses) {
        Value::Object o = membersOf(statusObject(st));
        put(o, "source", sourceObject(key));
        list.push_back(Value(std::move(o)));
    }
    body->push_back({"breakpoints", Value(std::move(list))});
}

void DapSession::setFunctionBreakpoints(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    std::vector<DapBreakpoints::FunctionRequest> requests;
    for (const Value& o : elementsOf(args, "breakpoints")) {
        DapBreakpoints::FunctionRequest r;
        r.name = textOf(o, "name");
        readSpec(o, &r);
        requests.push_back(r);
    }
    const auto statuses = breakpoints_.setFunctions(requests, map_);
    applyBreakpoints();
    Value::Array list;
    for (const auto& st : statuses) list.push_back(statusObject(st));
    body->push_back({"breakpoints", Value(std::move(list))});
}

void DapSession::setInstructionBreakpoints(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    std::vector<DapBreakpoints::InstructionRequest> requests;
    std::vector<bool> valid;
    for (const Value& o : elementsOf(args, "breakpoints")) {
        DapBreakpoints::InstructionRequest r;
        int thread = 1;
        std::uint16_t addr = 0;
        bool second = false;
        const bool ok = parseMemoryReference(textOf(o, "instructionReference"), &thread, &addr, &second);
        valid.push_back(ok);
        if (!ok) continue;
        r.thread = thread;
        r.addr = std::uint16_t(addr + intOf(o, "offset", 0));
        readSpec(o, &r);
        requests.push_back(r);
    }
    const auto statuses = breakpoints_.setInstructions(requests);
    applyBreakpoints();
    Value::Array list;
    std::size_t next = 0;
    for (bool ok : valid) {
        if (ok) list.push_back(statusObject(statuses[next++]));
        else list.push_back(Value::object({{"verified", Value(false)}, {"message", Value("Unknown instruction reference")}}));
    }
    body->push_back({"breakpoints", Value(std::move(list))});
}

void DapSession::dataBreakpointInfo(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    const std::string name = textOf(args, "name");
    if (intOf(args, "variablesReference", 0) != 0) {
        body->push_back({"dataId", Value()});
        body->push_back({"description", Value("Registers can't be watched; use a conditional breakpoint")});
        return;
    }
    // An address, symbol or expression.
    int thread = 1;
    std::uint16_t addr = 0;
    bool second = false;
    if (!parseMemoryReference(name, &thread, &addr, &second)) {
        const int frameId = static_cast<int>(intOf(args, "frameId", 1000));
        const calcu::debugger::ExpressionResult r = calcu::debugger::evaluate(name, frameContext(frameId));
        if (!r.ok || r.value < 0 || r.value > 0xFFFF) {
            body->push_back({"dataId", Value()});
            body->push_back({"description", Value("Not a memory address")});
            return;
        }
        thread = std::max(1, frameThread(frameId));
        addr = std::uint16_t(r.value);
    }
    const int length = std::max<int>(1, static_cast<int>(intOf(args, "bytes", 1)));
    body->push_back({"dataId", Value(std::to_string(thread) + ":" + (second ? "1" : "0") + ":" + std::to_string(addr) + ":" +
                                     std::to_string(length))});
    body->push_back({"description", Value(std::string(second ? "#" : "") + hex(addr, 4) + " (" + std::to_string(length) +
                                          " byte" + (length > 1 ? "s" : "") + ")")});
    body->push_back({"accessTypes", Value(Value::Array{Value("read"), Value("write"), Value("readWrite")})});
    body->push_back({"canPersist", Value(true)});
}

void DapSession::setDataBreakpoints(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    std::vector<DataBreakpointSpec> requests;
    for (const Value& o : elementsOf(args, "breakpoints")) {
        const std::string id = textOf(o, "dataId");
        std::vector<std::string> parts;
        std::size_t from = 0;
        for (std::size_t at; (at = id.find(':', from)) != std::string::npos; from = at + 1) parts.push_back(id.substr(from, at - from));
        parts.push_back(id.substr(from));
        if (parts.size() != 4) continue;
        DataBreakpointSpec d;
        d.thread = std::atoi(parts[0].c_str());
        d.second = std::atoi(parts[1].c_str()) != 0;
        d.addr = std::uint16_t(std::strtoul(parts[2].c_str(), nullptr, 10));
        d.length = std::uint16_t(std::max(1, std::atoi(parts[3].c_str())));
        const std::string access = textOf(o, "accessType", "write");
        d.access = access == "read" ? DataAccess::Read : access == "readWrite" ? DataAccess::ReadWrite : DataAccess::Write;
        readSpec(o, &d);
        requests.push_back(d);
    }
    const auto statuses = breakpoints_.setData(requests);
    applyBreakpoints();
    Value::Array list;
    for (const auto& st : statuses) list.push_back(statusObject(st));
    body->push_back({"breakpoints", Value(std::move(list))});
}

// ── Execution ─────────────────────────────────────────────────────────────

void DapSession::continueRequest(Body* body, std::string* error) {
    if (!ready(error)) return;
    resume();
    body->push_back({"allThreadsContinued", Value(true)});
}

void DapSession::pause(std::string* error) {
    if (!ready(error)) return;
    pauseMachine(false);
}

void DapSession::step(const Value& args, StepKind kind, std::string* error) {
    if (!ready(error)) return;
    const bool instruction = textOf(args, "granularity") == "instruction";
    const DapTargets t = targets();
    const bool verbose = boolOf(args, "verbose");
    if (calcu::dap::step(runControl(), t, map_, threadOf(args), kind, !instruction, verbose).ok) noteRunning();
}

// ── Code and memory ───────────────────────────────────────────────────────

void DapSession::disassemble(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    int thread = 1;
    std::uint16_t base = 0;
    bool second = false;
    if (!memoryArgs(args, &thread, &base, &second, error)) return;
    const DapTargets t = targets();
    const int instructionOffset = static_cast<int>(intOf(args, "instructionOffset", 0));
    const int count = static_cast<int>(intOf(args, "instructionCount", 0));

    // Instruction boundaries before `base`: decode forward from a little
    // earlier and keep a start that lands exactly on `base`.
    std::uint16_t start = base;
    if (instructionOffset < 0) {
        const int back = -instructionOffset;
        std::vector<std::uint16_t> best;
        for (int slack = 0; slack < 6 && best.size() < std::size_t(back); slack++) {
            std::vector<std::uint16_t> starts;
            std::uint16_t a = std::uint16_t(base - back * 4 - slack);
            while (a != base && std::uint16_t(base - a) <= std::uint16_t(back * 4 + slack)) {
                starts.push_back(a);
                a = std::uint16_t(a + t.decode(thread, a).len);
            }
            if (a == base && starts.size() > best.size()) best = starts;
        }
        if (best.size() >= std::size_t(back)) start = best[best.size() - std::size_t(back)];
        else start = best.empty() ? base : best.front();
    } else {
        for (int i = 0; i < instructionOffset; i++) start = std::uint16_t(start + t.decode(thread, start).len);
    }

    const std::function<std::string(std::uint16_t)> names = namer(thread);
    const calcu::debugger::BankMatch match = t.bankMatch();
    const calcu::debugger::CodePeek peek = t.codePeek();
    Value::Array list;
    std::string lastFile;
    std::uint16_t a = start;
    for (int i = 0; i < count; i++) {
        const Decoded d = t.decode(thread, a, names);
        std::string bytes;
        for (std::uint32_t k = 0; k < d.len; k++) {
            std::uint8_t b = 0;
            t.peek(thread, false, std::uint16_t(a + k), &b);
            if (!bytes.empty()) bytes += ' ';
            bytes += hexDigits(b, 2);
        }
        Value::Object ins{{"address", Value(memoryReference(thread, a))},
                          {"instructionBytes", Value(bytes)},
                          {"instruction", Value(d.text)}};
        const std::string label = map_.symbolAt(thread, a, match);
        if (!label.empty()) put(ins, "symbol", Value(label));
        calcu::debugger::SourceLocation loc;
        if (map_.lookup(thread, a, match, &loc, peek)) {
            if (loc.file != lastFile) put(ins, "location", sourceObject(loc.file));
            lastFile = loc.file;
            put(ins, "line", Value(loc.line));
        }
        list.push_back(Value(std::move(ins)));
        a = std::uint16_t(a + d.len);
    }
    body->push_back({"instructions", Value(std::move(list))});
}

void DapSession::readMemory(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    int thread = 1;
    std::uint16_t addr = 0;
    bool second = false;
    if (!memoryArgs(args, &thread, &addr, &second, error)) return;
    const int count = static_cast<int>(std::min<std::int64_t>(intOf(args, "count", 0), 0x10000));
    const DapTargets t = targets();
    std::string data;
    int unreadable = 0;
    for (int i = 0; i < count; i++) {
        std::uint8_t b = 0;
        if (!t.peek(thread, second, std::uint16_t(addr + i), &b)) {
            if (data.empty()) {   // leading unreadable bytes are reported, not sent
                unreadable++;
                continue;
            }
            break;
        }
        data += static_cast<char>(b);
    }
    body->push_back({"address", Value(memoryReference(thread, std::uint16_t(addr + unreadable), second))});
    body->push_back({"data", Value(sessions::base64(data))});
    if (unreadable) body->push_back({"unreadableBytes", Value(unreadable)});
}

void DapSession::writeMemory(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    int thread = 1;
    std::uint16_t addr = 0;
    bool second = false;
    if (!memoryArgs(args, &thread, &addr, &second, error)) return;
    const std::string data = sessions::unbase64(textOf(args, "data"));
    const DapTargets t = targets();
    int written = 0;
    for (const char c : data) {
        if (!t.poke(thread, second, std::uint16_t(addr + written), std::uint8_t(c))) break;
        written++;
    }
    body->push_back({"bytesWritten", Value(written)});
    if (written < int(data.size()) && written == 0) *error = "Memory at " + hex(addr, 4) + " isn't writable";
    else
        event("memory", Body{{"memoryReference", Value(memoryReference(thread, addr, second))},
                             {"offset", Value(0)},
                             {"count", Value(written)}});
}

void DapSession::evaluate(const Value& args, Body* body, std::string* error) {
    if (!ready(error)) return;
    if (consoleCommand(args)) return console(args, body, error);
    const int frameId = static_cast<int>(intOf(args, "frameId", targets().busOwner() * 1000));
    const calcu::debugger::ExpressionResult r = calcu::debugger::evaluate(textOf(args, "expression"), frameContext(frameId));
    if (!r.ok) {
        *error = r.error;
        return;
    }
    const bool address = r.value >= 0 && r.value <= 0xFFFF;
    const std::string text =
        address ? hex(std::uint32_t(r.value), r.value > 0xFF ? 4 : 2) + " (" + std::to_string(r.value) + ")" : std::to_string(r.value);
    body->push_back({"result", Value(text)});
    body->push_back({"variablesReference", Value(0)});
    if (address) body->push_back({"memoryReference", Value(memoryReference(std::max(1, frameThread(frameId)), std::uint16_t(r.value)))});
}

// The display as the product reads it (DapProduct::displayText). Needs no
// DAP session, only a machine.
void DapSession::displayText(Body* body, std::string* error) {
    calcu::machine::Machine* m = ctx_.machine();
    const calcu::machine::DisplayOutput* d = ctx_.display();
    if (!m || !d || !deps_.product->displayText) {
        *error = "No machine is running";
        return;
    }
    *body = membersOf(deps_.product->displayText(*m, *d));
}

} // namespace calcu::dap
