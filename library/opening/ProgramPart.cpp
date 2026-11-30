#include "opening/ProgramPart.hpp"

#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"
#include "typing/Awaitable.hpp"
#include "typing/TypingSupport.hpp"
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

std::variant<ProgramBytes, std::string> imageOf(const ProgramLoader& loader, const Value& a) {
    return loader.image(bytesOf(a), static_cast<int>(sessions::truncatedIntegerArg(a, "file", 0)));
}

} // namespace

ProgramPart::ProgramPart(ProgramLoader& loader, typing::TypingPart& typing)
    : loader_(loader),
      typing_(typing),
      basicKind_(ProgramKind::Basic, loader),
      codeKind_(ProgramKind::MachineCode, loader) {}

void ProgramPart::attach(sessions::SessionSetup& setup) {
    const char* busy = sessions::kAnotherOperationRuns;
    sessions::StreamTopic* opened = &setup.streamTopic(kProgramOpenedTopic, sessions::History::None);
    basicKind_.setTopic(opened);
    codeKind_.setTopic(opened);

    setup.request(kProgramKindRequest, [this, busy](const Value& a, SessionContext& ctx) {
        if (ctx.busy()) return sessions::replyRefused(busy);
        return sessions::replyGiven(
            std::make_shared<ProgramKindReply>(loader_.describe(bytesOf(a), sessions::textArg(a, "name"))));
    });

    setup.command(kLoadBasicCommand, [this, busy](const Value& a, SessionContext& ctx) -> CommandOutcome {
        if (ctx.busy()) return Refused{busy};
        const std::string name = sessions::textArg(a, "name");
        auto img = imageOf(loader_, a);
        if (const auto* why = std::get_if<std::string>(&img)) return Refused{programRefusal(name, *why)};
        if (!ctx.machine()) return Refused{sessions::kNoMachine};
        const std::string refused = loader_.loadBasic(*ctx.machine(), std::get<ProgramBytes>(img), ctx.appLog());
        if (!refused.empty()) return Refused{programRefusal(name, refused)};
        return Done{};
    });

    if (loader_.capabilities().typesIn)
        setup.command(kTypeBasicCommand, [this, busy](const Value& a, SessionContext& ctx) -> CommandOutcome {
            if (ctx.busy()) return Refused{busy};
            const std::string name = sessions::textArg(a, "name");
            const ProgramBytes bytes = bytesOf(a);
            const ProgramClass c = loader_.classify(bytes);
            // A listing, or other text (a line without a number is still
            // typed, and then not stored).
            if (c.form != ProgramForm::Listing && c.form != ProgramForm::Text) {
                const std::string why = c.form == ProgramForm::Empty ? "The file is empty."
                                                                     : "Only a BASIC listing (text) can be typed in.";
                return Refused{programRefusal(name, why)};
            }
            std::string listing(bytes.begin(), bytes.end());
            return sessions::StartOperation{[this, listing, name](OperationContext& op) {
                return typeOperation(this, op, listing, name);
            }};
        });

    setup.request(kCodePlanRequest, [this, busy](const Value& a, SessionContext& ctx) {
        if (ctx.busy()) return sessions::replyRefused(busy);
        if (!ctx.machine()) return sessions::replyRefused(sessions::kNoMachine);
        auto img = imageOf(loader_, a);
        if (const auto* why = std::get_if<std::string>(&img)) return sessions::replyRefused(*why);
        const ProgramBytes& image = std::get<ProgramBytes>(img);
        auto choice = loader_.codeChoice(a);
        if (const auto* why = std::get_if<std::string>(&choice)) {
            // The text is no address: the plan without one, refused with the hint.
            auto r = std::make_shared<CodePlanReply>(loader_.planCode(*ctx.machine(), image, {}));
            r->refusal = *why;
            r->where.clear();
            r->needsAddress = false;   // an address was given; it is no address
            return sessions::replyGiven(std::move(r));
        }
        return sessions::replyGiven(
            std::make_shared<CodePlanReply>(loader_.planCode(*ctx.machine(), image, std::get<CodeChoice>(choice))));
    });

    setup.command(kLoadCodeCommand, [this, busy](const Value& a, SessionContext& ctx) -> CommandOutcome {
        if (ctx.busy()) return Refused{busy};
        const std::string name = sessions::textArg(a, "name");
        if (!ctx.machine()) return Refused{sessions::kNoMachine};
        auto img = imageOf(loader_, a);
        if (const auto* why = std::get_if<std::string>(&img)) return Refused{programRefusal(name, *why)};
        auto choice = loader_.codeChoice(a);
        if (const auto* why = std::get_if<std::string>(&choice)) return Refused{programRefusal(name, *why)};
        auto loaded = loader_.loadCode(*ctx.machine(), std::get<ProgramBytes>(img), std::get<CodeChoice>(choice));
        if (const auto* why = std::get_if<std::string>(&loaded)) return Refused{programRefusal(name, *why)};
        CodeLoaded& code = std::get<CodeLoaded>(loaded);
        auto reply = std::make_shared<CodeLoadedReply>(std::move(code.reply));
        // `run` starts code whose file names where to start; else nothing is started.
        if (!sessions::flagArg(a, "run") || code.startCommand.empty()) return Done{std::move(reply)};
        const std::string command = code.startCommand;
        reply->started = true;
        sessions::PayloadPtr payload = std::move(reply);
        return sessions::StartOperation{[this, payload, command](OperationContext& op) {
            return startOperation(this, op, payload, command);
        }};
    });
}

sessions::Task<OperationResult> ProgramPart::typeOperation(ProgramPart* self, OperationContext& ctx,
                                                           std::string listing, std::string name) {
    machine::Machine* m = ctx.session().machine();
    if (!m) co_return OperationResult{false, sessions::kNoMachine};
    const TypedIn r = co_await self->loader_.typeIn(ctx, self->typing_.engine(), *m, listing);
    if (r.ok) co_return OperationResult{};
    co_return OperationResult{false, programRefusal(name, typedInReason(r))};
}

sessions::Task<OperationResult> ProgramPart::startOperation(ProgramPart* self, OperationContext& ctx,
                                                            sessions::PayloadPtr loaded, std::string command) {
    machine::Machine* m = ctx.session().machine();
    if (!m) co_return OperationResult{false, sessions::kNoMachine};
    typing::TypeOptions o;
    o.origin = typing::Origin::Preset;
    const typing::TypeResult t = co_await typing::typeTextAndWait(ctx, self->typing_.engine(), command,
                                                                  /*enter=*/true, o);
    if (!t.done) co_return OperationResult{false, t.reason};
    // Idle is prompt readiness held for 20 frames in a row; waited for at
    // most the bound (an hour), then done all the same with a log line.
    const machine::TickRate rate = m->descriptor().tickRate;
    const machine::Ticks frame = OperationContext::runPiece(rate);
    const auto bound = static_cast<machine::Ticks>(self->idleBound_ * rate);
    machine::Ticks spent = 0;
    int held = 0;
    while (held < 20) {
        if (spent >= bound) {
            ctx.session().log("load-code: " + command + " was not idle after " +
                              (self->idleBound_ >= 3600 ? std::string("an hour")
                                                        : std::to_string(static_cast<int>(self->idleBound_)) + " s") +
                              " of emulated time; done all the same.");
            break;
        }
        spent += co_await ctx.run(frame);
        machine::Machine* now = ctx.session().machine();
        auto* support = now ? machine::first<typing::TypingSupport>(*now) : nullptr;
        if (support && support->promptReady().value_or(false)) held++;
        else held = 0;
    }
    co_return OperationResult{true, {}, loaded};
}

} // namespace calcu::opening
