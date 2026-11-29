#include "debugger/Coverage.hpp"
#include "debugger/TextFields.hpp"
#include "files/Files.hpp"
#include "sessions/LibraryTopics.hpp"
#include <span>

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
        out += ' ' + (c.bank ? hexField(*c.bank, 2) : std::string("-"));
        out += ' ' + hexField(c.address, space ? addressDigits(space->size) : 4);
        out += ' ' + std::to_string(c.exec) + ' ' + std::to_string(c.read) + ' ' + std::to_string(c.write) + '\n';
    }
    return out;
}

std::optional<std::string> saveCoverage(sessions::SessionContext& c, const TraceSession& trace,
                                        const std::string& name, const std::string& text) {
    if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos)
        return std::string("coverage-save takes a file name without a folder.");
    if (text.size() > trace.limitBytes())
        return "The coverage is larger than the size limit of " + std::to_string(trace.limitBytes() / (1024 * 1024)) +
               " MB.";
    const TraceSetup& setup = trace.setup();
    const std::optional<settings::Paths::Ensured> folder =
        setup.folder ? setup.folder() : std::optional<settings::Paths::Ensured>();
    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
    if (!folder) {
        // Handed to the user to keep where a listener takes it (the Web), as a trace.
        if (!setup.handOver || !c.hostOffers(sessions::HostService::KeepFile))
            return std::string("There is no folder for coverage files.");
        c.askHost(sessions::HostService::KeepFile,
                  sessions::Value::object({{"name", name},
                                           {"bytes", sessions::Value(std::vector<std::uint8_t>(bytes.begin(), bytes.end()))},
                                           {"mediaType", "text/plain"},
                                           {"kind", "coverage"}}),
                  [log = &c.appLog(), name](const sessions::ServiceAnswer& a) {
                      if (const auto failed = sessions::serviceFailure(a))
                          log->warn("The coverage " + name + " was not kept: " + *failed);
                  });
        return std::nullopt;
    }
    if (!folder->ok) {
        std::string why = "The trace folder cannot be written: " + folder->problem;
        if (why.back() != '.') why += '.';
        return why;
    }
    std::string error;
    std::unique_ptr<TraceFile> f =
        TraceFile::open(files::fromPath(files::toPath(folder->path) / files::toPath(name)), &error);
    if (!f) return error;
    f->write(bytes);
    f->close();
    if (!f->problem().empty()) {
        c.appLog().warn("The coverage " + name + " was not written completely: " + f->problem());
        return "The coverage " + name + " was not written completely: " + f->problem() + ".";
    }
    return std::nullopt;
}

} // namespace calcu::debugger
