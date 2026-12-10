#include "opening/ProgramFileKind.hpp"

#include "machine/ProgramMachines.hpp"
#include "opening/AssemblySource.hpp"
#include "opening/Classify.hpp"
#include "sessions/Args.hpp"
#include "sessions/LibraryTopics.hpp"
#include <memory>

namespace calcu::opening {

using sessions::CommandOutcome;
using sessions::Done;
using sessions::Refused;
using sessions::Value;

Value ProgramOpenedPayload::toValue() const {
    return Value::object({{"name", name},
                          {"kind", kind},
                          {"bytes", Value(Value::Bytes(bytes))},
                          {"path", path},
                          {"usage", sessions::textsValue(usage)}});
}

bool ProgramFileKind::takes(const OpenedFile& f) const {
    return f.bytes && loader_.kindOf(*f.bytes, fileNameOf(f)) == which_;
}

bool ProgramFileKind::takesChosen(const OpenedFile& f) const {
    return f.bytes && loader_.kindOfChosen(*f.bytes, fileNameOf(f)) == which_;
}

CommandOutcome ProgramFileKind::open(const OpenedFile& f, Way way, sessions::SessionContext& ctx) {
    return open(f, way, ctx, {});
}

CommandOutcome ProgramFileKind::open(const OpenedFile& f, Way way, sessions::SessionContext& ctx,
                                     std::vector<std::string> usage) {
    const std::string name = fileNameOf(f);
    const ProgramBytes& bytes = *f.bytes;   // takes() saw them
    if (way != Way::Harness && topic_) {
        auto p = std::make_shared<ProgramOpenedPayload>();
        p->name = name;
        p->kind = std::string(programKindName(which_));
        p->bytes = bytes;
        p->path = f.path.value_or(std::string());
        p->usage = std::move(usage);
        topic_->append(std::move(p));
        return Done{};
    }
    // The harness has no dialogs: a container's first program, no address.
    if (ctx.busy()) return Refused{sessions::kAnotherOperationRuns};
    if (!ctx.machine()) return Refused{sessions::kNoMachine};
    auto image = loader_.image(bytes, 0);
    if (const auto* why = std::get_if<std::string>(&image)) return Refused{programRefusal(name, *why)};
    const ProgramBytes& program = std::get<ProgramBytes>(image);
    if (which_ == ProgramKind::Basic) {
        const std::string refused = loader_.loadBasic(*ctx.machine(), program, ctx.appLog());
        if (!refused.empty()) return Refused{programRefusal(name, refused)};
        return Done{};
    }
    auto loaded = loader_.loadCode(*ctx.machine(), program, {});
    if (const auto* why = std::get_if<std::string>(&loaded)) return Refused{programRefusal(name, *why)};
    return Done{};
}

bool AssemblySourceKind::takesName(std::string_view lowerName) const { return isAssemblySourceName(lowerName); }

bool AssemblySourceKind::takes(const OpenedFile& f) const { return f.bytes && isAssemblySource(loader_, *f.bytes, fileNameOf(f)); }

CommandOutcome AssemblySourceKind::open(const OpenedFile& f, Way way, sessions::SessionContext& ctx) {
    const std::string name = fileNameOf(f);
    auto assembled = assembleForLoading(loader_, name, f.path, *f.bytes, ctx.appLog());   // takes() saw the bytes
    if (const auto* why = std::get_if<std::string>(&assembled)) return Refused{*why};
    AssembledProgram& a = std::get<AssembledProgram>(assembled);
    if (ctx.machine())
        if (std::string why = machine::wrongMachine(name, a.machines, ctx.machine()->model()); !why.empty())
            return Refused{why};
    // On as the loadable file would open.
    OpenedFile produced;
    produced.name = a.name;
    if (!a.path.empty()) produced.path = a.path;
    const ProgramKind kind = loader_.kindOf(a.bytes, a.name);
    produced.bytes = std::move(a.bytes);
    if (kind == ProgramKind::Basic) return basic_.open(produced, way, ctx);
    if (kind == ProgramKind::MachineCode) return code_.open(produced, way, ctx, std::move(a.usage));
    const std::string words = loader_.describe(*produced.bytes, produced.name).words;
    return Refused{name + " assembles into " + produced.name + ", which this product does not load" +
                   (words.empty() ? std::string(".") : " (it holds " + words + ").")};
}

} // namespace calcu::opening
