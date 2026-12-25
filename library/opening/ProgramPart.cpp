#include "opening/ProgramPart.hpp"

#include "debugger/Inspector.hpp"
#include "files/Files.hpp"
#include "opening/AssemblySource.hpp"
#include "presets/IdleWatch.hpp"
#include "sessions/Args.hpp"
#include "sessions/Json.hpp"
#include "sessions/LibraryTopics.hpp"
#include "typing/Awaitable.hpp"
#include <memory>
#include <variant>

namespace calcu::opening {

using sessions::CommandOutcome;
using sessions::Done;
using sessions::OperationContext;
using sessions::OperationResult;
using sessions::Refused;
using sessions::SessionContext;
using sessions::Value;

namespace {

ProgramBytes bytesOf(const Value& a) { return sessions::bytesArg(a, "bytes").value_or(ProgramBytes{}); }

std::variant<ProgramBytes, std::string> imageOf(const ProgramLoader& loader, const Value& a, const ProgramBytes& bytes) {
    return loader.image(bytes, static_cast<int>(sessions::truncatedIntegerArg(a, "file", 0)));
}

std::variant<ProgramBytes, std::string> imageOf(const ProgramLoader& loader, const Value& a) {
    return imageOf(loader, a, bytesOf(a));
}

} // namespace

ProgramPart::ProgramPart(ProgramLoaderOf loader, std::function<machine::ModelId()> startModel,
                         typing::TypingPart& typing, presets::ProductRules& rules)
    : loaders_{std::move(loader),
               [this, startModel = std::move(startModel)] {
                   machine::Machine* m = ctx_ ? ctx_->machine() : nullptr;
                   return m ? m->model() : startModel();
               }},
      typing_(typing),
      rules_(rules),
      basicKind_(ProgramKind::Basic, loaders_),
      codeKind_(ProgramKind::MachineCode, loaders_),
      asmKind_(loaders_, basicKind_, codeKind_) {}

void ProgramPart::attach(sessions::SessionSetup& setup) {
    ctx_ = &setup.context();
    const char* busy = sessions::kAnotherOperationRuns;
    sessions::StreamTopic* opened = &setup.streamTopic(kProgramOpenedTopic, sessions::History::None);
    basicKind_.setTopic(opened);
    codeKind_.setTopic(opened);
    inspectorText_ = &setup.streamTopic(debugger::kInspectorTextTopic, sessions::History::None);

    setup.request(kProgramKindRequest, [this, busy](const Value& a, SessionContext& ctx) {
        if (ctx.busy()) return sessions::replyRefused(busy);
        return sessions::replyGiven(
            std::make_shared<ProgramKindReply>(loaders_.now().describe(bytesOf(a), sessions::textArg(a, "name"))));
    });

    setup.command(kLoadBasicCommand, [this, busy](const Value& a, SessionContext& ctx) -> CommandOutcome {
        if (ctx.busy()) return Refused{busy};
        const std::string name = sessions::textArg(a, "name");
        ProgramLoader& loader = loaders_.now();
        auto img = imageOf(loader, a);
        if (const auto* why = std::get_if<std::string>(&img)) return Refused{programRefusal(name, *why)};
        if (!ctx.machine()) return Refused{sessions::kNoMachine};
        const std::string refused = loader.loadBasic(*ctx.machine(), std::get<ProgramBytes>(img), ctx.appLog());
        if (!refused.empty()) return Refused{programRefusal(name, refused)};
        return Done{};
    });

    setup.request(kCodePlanRequest, [this, busy](const Value& a, SessionContext& ctx) {
        if (ctx.busy()) return sessions::replyRefused(busy);
        if (!ctx.machine()) return sessions::replyRefused(sessions::kNoMachine);
        ProgramLoader& loader = loaders_.now();
        auto img = imageOf(loader, a);
        if (const auto* why = std::get_if<std::string>(&img)) return sessions::replyRefused(*why);
        const ProgramBytes& image = std::get<ProgramBytes>(img);
        auto choice = loader.codeChoice(a);
        if (const auto* why = std::get_if<std::string>(&choice)) {
            // The text is no address: the plan without one, refused with the hint.
            auto r = std::make_shared<CodePlanReply>(loader.planCode(*ctx.machine(), image, {}));
            r->refusal = *why;
            r->where.clear();
            r->needsAddress = false;   // an address was given; it is no address
            return sessions::replyGiven(std::move(r));
        }
        return sessions::replyGiven(
            std::make_shared<CodePlanReply>(loader.planCode(*ctx.machine(), image, std::get<CodeChoice>(choice))));
    });

    setup.command(kLoadCodeCommand, [this, busy](const Value& a, SessionContext& ctx) -> CommandOutcome {
        if (ctx.busy()) return Refused{busy};
        const std::string name = sessions::textArg(a, "name");
        if (!ctx.machine()) return Refused{sessions::kNoMachine};
        ProgramLoader& loader = loaders_.now();
        ProgramBytes bytes = bytesOf(a);
        // How to start it as the program says (`.usage`): given by the
        // frontend that had the source assembled, or the source's own.
        std::vector<std::string> usage = sessions::textsArg(a, "usage");
        // An assembly source (the harness's load-code): its loadable file.
        if (isAssemblySource(loader, bytes, name)) {
            const std::string path = sessions::textArg(a, "path");
            auto assembled = assembleForLoading(loader, files::plainFileName(name),
                                                path.empty() ? std::optional<std::string>() : path, bytes,
                                                &ctx.machine()->descriptor(),
                                                ctx.appLog());
            if (const auto* why = std::get_if<std::string>(&assembled)) return Refused{*why};
            bytes = std::move(std::get<AssembledProgram>(assembled).bytes);
            usage = std::move(std::get<AssembledProgram>(assembled).usage);
        }
        auto img = imageOf(loader, a, bytes);
        if (const auto* why = std::get_if<std::string>(&img)) return Refused{programRefusal(name, *why)};
        auto choice = loader.codeChoice(a);
        if (const auto* why = std::get_if<std::string>(&choice)) return Refused{programRefusal(name, *why)};
        auto loaded = loader.loadCode(*ctx.machine(), std::get<ProgramBytes>(img), std::get<CodeChoice>(choice));
        if (const auto* why = std::get_if<std::string>(&loaded)) return Refused{programRefusal(name, *why)};
        CodeLoaded& code = std::get<CodeLoaded>(loaded);
        showLoaded(files::plainFileName(name), code, sessions::flagArg(a, "run"), std::move(usage));
        auto reply = std::make_shared<CodeLoadedReply>(std::move(code.reply));
        if (!reply->started) return Done{std::move(reply)};
        const std::string command = code.startCommand;
        // `wait` (the default): done once the machine is idle, for a script
        // that goes on from there; the GUIs send `wait: false` and get the
        // machine back as soon as the command is typed, whatever the code does.
        const bool wait = sessions::boolOf(a, "wait", true);
        sessions::PayloadPtr payload = std::move(reply);
        return sessions::StartOperation{[this, payload, command, wait](OperationContext& op) {
            return startOperation(this, op, payload, command, wait);
        }};
    });
}

void ProgramPart::showLoaded(std::string_view name, CodeLoaded& code, bool run, std::vector<std::string> usage) {
    CodeLoadedReply& reply = code.reply;
    // `run` starts code whose file names where to start (an assembly
    // source's `.entry`), `.usage` lines or not.
    reply.started = run && !code.startCommand.empty();
    // The program's own words win over what the loader can only guess.
    if (!usage.empty()) {
        reply.usage = std::move(usage);
        reply.newCommand.clear();
        reply.newNote.clear();
        reply.callCommand.clear();
        reply.callNote.clear();
    }
    // What was loaded stays readable in the INSPECTOR while the machine runs.
    showText(codeLoadedLines(name, reply), false);
}

void ProgramPart::clearInspector() { showText({}, true); }

void ProgramPart::showText(std::vector<std::string> lines, bool clear) {
    if (!inspectorText_) return;
    auto text = std::make_shared<debugger::InspectorText>();
    text->lines = std::move(lines);
    text->clear = clear;
    inspectorText_->append(std::move(text));
}

sessions::Task<OperationResult> ProgramPart::startOperation(ProgramPart* self, OperationContext& ctx,
                                                            sessions::PayloadPtr loaded, std::string command,
                                                            bool wait) {
    machine::Machine* m = ctx.session().machine();
    if (!m) co_return OperationResult{false, sessions::kNoMachine};
    // Idle as after a preset's `program:`: the product's idle rule, waited
    // for at most the bound (an hour), then done all the same with a log line.
    typing::TypeOptions o;
    o.origin = typing::Origin::Preset;
    const typing::TypeResult t = co_await typing::typeTextAndWait(ctx, self->typing_.engine(), command,
                                                                  /*enter=*/true, o);
    if (!t.done) co_return OperationResult{false, t.reason};
    if (!wait) co_return OperationResult{true, {}, loaded};
    presets::IdleWatch watch(self->rules_.forModel(m->model()).idle());
    const auto bound = static_cast<machine::Ticks>(self->idleBound_ * m->descriptor().tickRate);
    const presets::IdleOutcome w = co_await watch.wait(ctx, bound);
    if (w.noMachine) co_return OperationResult{false, sessions::kNoMachine};
    if (w.paused) co_return OperationResult{false, "The machine is paused."};
    if (w.boundReached)
        ctx.session().log("load-code: " + command + " was not idle after " +
                          (self->idleBound_ >= 3600 ? std::string("an hour")
                                                    : std::to_string(static_cast<int>(self->idleBound_)) + " s") +
                          " of emulated time; done all the same.");
    co_return OperationResult{true, {}, loaded};
}

} // namespace calcu::opening
