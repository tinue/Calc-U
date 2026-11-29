#include "debugger/WatchLog.hpp"
#include "files/Files.hpp"
#include "sessions/LibraryTopics.hpp"
#include <algorithm>
#include <cstdio>
#include <span>

namespace calcu::debugger {

namespace {

std::string hex(std::uint64_t v, int digits) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "0x%0*llx", std::max(1, digits), static_cast<unsigned long long>(v));
    return buf;
}

// The digits of an address of a space of `size` cells, as the harness writes them.
int addressDigits(std::uint64_t size) {
    int bits = 4;
    while (bits < 64 && size > 1 && (size - 1) >> bits) bits += 4;
    return bits / 4;
}

} // namespace

std::string watchLogLine(const machine::Debugging& d, std::size_t target, const machine::WatchHit& h,
                         std::optional<std::uint64_t> cycle) {
    const machine::TargetInfo& info = d.target(target).info();
    const machine::SpaceInfo* code = info.codeSpace < info.spaces.size() ? &info.spaces[info.codeSpace] : nullptr;
    const machine::SpaceInfo* space = h.space < info.spaces.size() ? &info.spaces[h.space] : nullptr;
    std::string l = cycle ? std::to_string(*cycle) : std::string("-");
    l += ' ' + hex(h.pc, code ? addressDigits(code->size) : 4);
    l += ' ' + (h.bank ? hex(*h.bank, 2) : std::string("-"));
    l += ' ' + info.name.value;
    l += ' ' + (space ? space->name : std::to_string(h.space));
    l += ' ' + hex(h.address, space ? addressDigits(space->size) : 4);
    l += h.write ? " w " : " r ";
    l += h.value ? hex(*h.value, ((space ? space->cellBits : 8) + 3) / 4) : std::string("-");
    return l;
}

std::optional<std::string> WatchLog::start(sessions::SessionContext& c, std::string name) {
    if (!c.machine()) return std::string(sessions::kNoMachine);
    if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos)
        return std::string("watch-log takes a file name without a folder, or off.");
    if (running()) end(c, Ending::Off);   // one log at a time
    const TraceSetup& setup = trace_.setup();
    const std::optional<settings::Paths::Ensured> folder =
        setup.folder ? setup.folder() : std::optional<settings::Paths::Ensured>();
    if (!folder) {
        // Kept in memory where a listener takes it (the Web), as a trace.
        if (!setup.handOver || !c.hostOffers(sessions::HostService::KeepFile))
            return std::string("There is no folder for watch logs.");
        file_ = TraceFile::inMemory();
    } else {
        if (!folder->ok) {
            std::string why = "The trace folder cannot be written: " + folder->problem;
            if (why.back() != '.') why += '.';
            return why;
        }
        std::string error;
        file_ = TraceFile::open(files::fromPath(files::toPath(folder->path) / files::toPath(name)), &error);
        if (!file_) return error;
    }
    name_ = std::move(name);
    put(c, kWatchLogFormat);
    return std::nullopt;
}

void WatchLog::put(sessions::SessionContext& c, const std::string& line) {
    const std::string text = line + '\n';
    if (file_->bytes() + text.size() > trace_.limitBytes()) {
        end(c, Ending::Limit);
        return;
    }
    file_->write(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
}

void WatchLog::hit(sessions::SessionContext& c, const machine::Debugging& d, std::size_t target,
                   const machine::WatchHit& h) {
    if (!running()) return;
    put(c, watchLogLine(d, target, h, d.target(target).cycles()));
}

void WatchLog::end(sessions::SessionContext& c, Ending why) {
    if (!running()) return;
    file_->close();
    const std::string name = name_;
    if (!file_->problem().empty())
        c.appLog().warn("The watch log " + name + " was not written completely: " + file_->problem());
    switch (why) {
    case Ending::Limit: {
        const std::string text = "The watch log " + name + " reached the size limit of " +
                                 std::to_string(trace_.limitBytes() / (1024 * 1024)) + " MB and ended.";
        c.notice(text);
        c.appLog().info(text);
        break;
    }
    case Ending::NewMachine: c.log("The watch log " + name + " ended: a new machine was built."); break;
    case Ending::Off: break;
    }
    if (file_->memory()) {   // handed to the user to keep
        std::vector<std::uint8_t> bytes = file_->takeMemory();
        c.askHost(sessions::HostService::KeepFile,
                  sessions::Value::object({{"name", name},
                                           {"bytes", sessions::Value(std::move(bytes))},
                                           {"mediaType", "text/plain"},
                                           {"kind", "watch-log"}}),
                  [log = &c.appLog(), name](const sessions::ServiceAnswer& a) {
                      if (const auto failed = sessions::serviceFailure(a))
                          log->warn("The watch log " + name + " was not kept: " + *failed);
                  });
    }
    file_.reset();
    name_.clear();
}

} // namespace calcu::debugger
