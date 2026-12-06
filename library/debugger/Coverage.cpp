#include "debugger/Coverage.hpp"
#include "debugger/TextFields.hpp"

namespace calcu::debugger {

namespace {

std::string word(const std::string& s) { return s.empty() ? std::string("-") : s; }

} // namespace

std::string coverageText(const ExecutionCounter& counter, const machine::Debugging& d, const std::string& product,
                         const std::string& model) {
    std::string out = std::string(kCoverageFormat) + ' ' + word(product) + ' ' + word(model) + '\n';
    for (const auto& c : counter.cells()) {
        const machine::TargetInfo* info = c.target < d.targetCount() ? &d.target(c.target).info() : nullptr;
        const machine::SpaceInfo* space = info && c.space < info->spaces.size() ? &info->spaces[c.space] : nullptr;
        out += info ? info->name.value : std::to_string(c.target);
        out += ' ' + (space ? space->name : std::to_string(c.space));
        out += ' ' + (c.bank ? bankText(space, c.address, *c.bank, c.vbank) : std::string("-"));
        out += ' ' + hexOf(c.address, space ? addressBits(space->size) : 16);
        out += ' ' + std::to_string(c.exec) + ' ' + std::to_string(c.read) + ' ' + std::to_string(c.write) + '\n';
    }
    return out;
}

std::optional<std::string> saveCoverage(sessions::SessionContext& c, const TraceSession& trace,
                                        const std::string& name, const std::string& text) {
    if (auto why = nameRefusal(name, "coverage-save takes a file name without a folder.")) return why;
    if (text.size() > trace.limitBytes())
        return "The coverage is larger than the size limit of " + std::to_string(trace.limitBytes() / (1024 * 1024)) +
               " MB.";
    constexpr OutputKind kCoverageOutput{"coverage", "coverage files", "coverage", "text/plain"};
    std::string why;
    std::unique_ptr<OutputFile> f = OutputFile::open(c, trace.setup(), kCoverageOutput, name, &why);
    if (!f) return why;
    f->write(text);
    return f->finish(c, OutputFile::Ending::Asked, trace.limitBytes());
}

} // namespace calcu::debugger
