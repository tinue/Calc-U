#include "opening/ProgramFileKind.hpp"

#include "opening/Classify.hpp"
#include "sessions/LibraryTopics.hpp"
#include <memory>

namespace calcu::opening {

using sessions::CommandOutcome;
using sessions::Done;
using sessions::Refused;
using sessions::Value;

Value ProgramOpenedPayload::toValue() const {
    return Value::object({{"name", name}, {"kind", kind}, {"bytes", Value(Value::Bytes(bytes))}, {"path", path}});
}

bool ProgramFileKind::takes(const OpenedFile& f) const {
    return f.bytes && loader_.kindOf(*f.bytes, fileNameOf(f)) == which_;
}

bool ProgramFileKind::takesChosen(const OpenedFile& f) const {
    return f.bytes && loader_.kindOfChosen(*f.bytes, fileNameOf(f)) == which_;
}

CommandOutcome ProgramFileKind::open(const OpenedFile& f, Way way, sessions::SessionContext& ctx) {
    const std::string name = fileNameOf(f);
    const ProgramBytes& bytes = *f.bytes;   // takes() saw them
    if (way != Way::Harness && topic_) {
        auto p = std::make_shared<ProgramOpenedPayload>();
        p->name = name;
        p->kind = std::string(programKindName(which_));
        p->bytes = bytes;
        p->path = f.path.value_or(std::string());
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

bool AssemblySourceKind::takesName(std::string_view lowerName) const {
    return lowerName.size() > 4 && endsWith(lowerName, ".asm");
}

bool AssemblySourceKind::takes(const OpenedFile& f) const {
    // Content over the name: a .asm file the loader reads as a program is one.
    return f.bytes && takesName(lowerAscii(fileNameOf(f))) &&
           loader_.kindOf(*f.bytes, fileNameOf(f)) == ProgramKind::None;
}

CommandOutcome AssemblySourceKind::open(const OpenedFile& f, Way, sessions::SessionContext&) {
    // Until libsharpdx has cuasm_assemble: the one place that refuses it.
    return Refused{fileNameOf(f) +
                   " is an assembly source, which this release cannot load yet; assemble it with cuasm and load the .bin."};
}

} // namespace calcu::opening
