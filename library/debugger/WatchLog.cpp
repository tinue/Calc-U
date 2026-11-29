#include "debugger/WatchLog.hpp"
#include "debugger/TextFields.hpp"
#include "sessions/LibraryTopics.hpp"

namespace calcu::debugger {

std::string watchLogLine(const machine::Debugging& d, std::size_t target, const machine::WatchHit& h,
                         std::optional<std::uint64_t> cycle) {
    const machine::TargetInfo& info = d.target(target).info();
    const machine::SpaceInfo* code = info.codeSpace < info.spaces.size() ? &info.spaces[info.codeSpace] : nullptr;
    const machine::SpaceInfo* space = h.space < info.spaces.size() ? &info.spaces[h.space] : nullptr;
    std::string l = cycle ? std::to_string(*cycle) : std::string("-");
    l += ' ' + hexField(h.pc, code ? addressDigits(code->size) : 4);
    l += ' ' + (h.bank ? hexField(*h.bank, 2) : std::string("-"));
    l += ' ' + info.name.value;
    l += ' ' + (space ? space->name : std::to_string(h.space));
    l += ' ' + hexField(h.address, space ? addressDigits(space->size) : 4);
    l += h.write ? " w " : " r ";
    l += h.value ? hexField(*h.value, ((space ? space->cellBits : 8) + 3) / 4) : std::string("-");
    return l;
}

constexpr OutputKind kWatchLogOutput{"watch log", "watch logs", "watch-log", "text/plain"};

std::optional<std::string> WatchLog::start(sessions::SessionContext& c, std::string name) {
    if (!c.machine()) return std::string(sessions::kNoMachine);
    if (auto why = nameRefusal(name, "watch-log takes a file name without a folder, or off.")) return why;
    if (running()) end(c, Ending::Asked);   // one log at a time
    std::string why;
    file_ = OutputFile::open(c, trace_.setup(), kWatchLogOutput, std::move(name), &why);
    if (!file_) return why;
    put(c, kWatchLogFormat);
    return std::nullopt;
}

void WatchLog::put(sessions::SessionContext& c, const std::string& line) {
    if (file_->bytes() + line.size() + 1 > trace_.limitBytes()) {
        end(c, Ending::Limit);
        return;
    }
    file_->write(line + '\n');
}

void WatchLog::hit(sessions::SessionContext& c, const machine::Debugging& d, std::size_t target,
                   const machine::WatchHit& h) {
    if (!running()) return;
    put(c, watchLogLine(d, target, h, d.target(target).cycles()));
}

void WatchLog::end(sessions::SessionContext& c, Ending why) {
    if (!running()) return;
    file_->finish(c, why, trace_.limitBytes());
    file_.reset();
}

} // namespace calcu::debugger
