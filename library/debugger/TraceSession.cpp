#include "debugger/TraceSession.hpp"
#include "files/Files.hpp"
#include "sessions/LibraryTopics.hpp"
#include <filesystem>

namespace calcu::debugger {

std::unique_ptr<OutputFile> OutputFile::open(sessions::SessionContext& c, const TraceSetup& setup,
                                             const OutputKind& kind, std::string name, std::string* why) {
    std::unique_ptr<OutputFile> f(new OutputFile(kind, std::move(name)));
    const std::optional<settings::Paths::Ensured> folder =
        setup.folder ? setup.folder() : std::optional<settings::Paths::Ensured>();
    if (!folder) {
        // Kept in memory where a listener takes it (the Web).
        if (!setup.handOver || !c.hostOffers(sessions::HostService::KeepFile)) {
            *why = std::string("There is no folder for ") + kind.plural + ".";
            return nullptr;
        }
        f->memory_ = true;
        return f;
    }
    if (!folder->ok) {   // one sentence, its final period once (a system message may end in one)
        *why = "The trace folder cannot be written: " + folder->problem;
        if (why->back() != '.') *why += '.';
        return nullptr;
    }
    const std::string path = files::fromPath(files::toPath(folder->path) / files::toPath(f->name_));
    errno = 0;
    f->out_.open(files::toPath(path), std::ios::binary | std::ios::trunc);
    if (!f->out_) {
        *why = std::string("The ") + kind.noun + " file " + path + " cannot be made: " + files::osReason(errno) + ".";
        return nullptr;
    }
    return f;
}

void OutputFile::write(std::span<const std::uint8_t> b) {
    if (memory_) {
        kept_.insert(kept_.end(), b.begin(), b.end());
    } else {
        errno = 0;
        out_.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
        if (!out_ && problem_.empty()) problem_ = files::osReason(errno);   // the first failure is the cause
    }
    bytes_ += b.size();
}

std::optional<std::string> OutputFile::finish(sessions::SessionContext& c, Ending why, std::uint64_t limitBytes) {
    if (!memory_ && out_.is_open()) {
        errno = 0;
        out_.close();
        if (!out_ && problem_.empty()) problem_ = files::osReason(errno);
    }
    const std::string what = std::string("The ") + kind_.noun + " " + name_;
    std::optional<std::string> incomplete;
    if (!problem_.empty()) {
        c.appLog().warn(what + " was not written completely: " + problem_);
        incomplete = what + " was not written completely: " + problem_ + ".";
    }
    switch (why) {
    case Ending::Limit: {
        const std::string text =
            what + " reached the size limit of " + std::to_string(limitBytes / (1024 * 1024)) + " MB and ended.";
        c.notice(text);
        c.appLog().info(text);
        break;
    }
    case Ending::NewMachine: c.log(what + " ended: a new machine was built."); break;
    case Ending::Asked: break;
    }
    if (memory_) {   // handed to the user to keep
        c.askHost(sessions::HostService::KeepFile,
                  sessions::Value::object({{"name", name_},
                                           {"bytes", sessions::Value(std::move(kept_))},
                                           {"mediaType", kind_.mediaType},
                                           {"kind", kind_.kind}}),   // what a page lists it as
                  // The answer comes later; the host's log outlives the session.
                  [log = &c.appLog(), what](const sessions::ServiceAnswer& a) {
                      if (const auto failed = sessions::serviceFailure(a)) log->warn(what + " was not kept: " + *failed);
                  });
    }
    return incomplete;
}

std::optional<std::string> nameRefusal(const std::string& name, const char* refusal) {
    if (name.empty() || name.find('/') != std::string::npos || name.find('\\') != std::string::npos)
        return std::string(refusal);
    return std::nullopt;
}

std::function<std::optional<settings::Paths::Ensured>()> traceFolderOf(const settings::Paths& paths) {
    return [&paths]() -> std::optional<settings::Paths::Ensured> {
        if (!paths.folder(settings::Folder::Traces)) return std::nullopt;
        return paths.ensure(settings::Folder::Traces);
    };
}

void TraceSession::setTopic(sessions::StateTopic* t) {
    topic_ = t;
    publish();
}

void TraceSession::publish() {
    if (!topic_) return;
    auto s = std::make_shared<TraceState>();
    s->running = running();
    s->fileName = name();
    topic_->set(std::move(s));
}

std::uint64_t TraceSession::limitBytes() const {
    long mb = setup_.limitMb ? setup_.limitMb() : 0;
    if (mb <= 0) mb = 50;
    return static_cast<std::uint64_t>(mb) * 1024 * 1024;
}

std::optional<std::string> TraceSession::start(sessions::SessionContext& c, std::string name, bool button,
                                               bool ofOperation) {
    machine::Machine* m = c.machine();
    if (!m) return std::string(sessions::kNoMachine);
    std::unique_ptr<TraceRecorder> recorder = setup_.recorder ? setup_.recorder(*m) : nullptr;
    if (!recorder) return std::string("The ") + m->model().value + " records no traces.";
    if (button && name.empty()) name = recorder->buttonFileName();
    if (auto why = traceNameRefusal(name)) return why;
    if (running()) end(c, Ending::Off);   // one trace at a time

    std::string why;
    std::unique_ptr<OutputFile> file = OutputFile::open(c, setup_, kTraceOutput, std::move(name), &why);
    if (!file) return why;   // the step fails
    recorder_ = std::move(recorder);
    file_ = std::move(file);
    ofOperation_ = ofOperation;
    recorder_->begin(buffer_);
    write();
    publish();
    return std::nullopt;
}

void TraceSession::pump(sessions::SessionContext& c) {
    if (!running()) return;
    const std::uint64_t limit = limitBytes();
    const std::uint64_t used = file_->bytes() + recorder_->endBytes();
    const std::uint64_t budget = used >= limit ? 0 : limit - used;
    const bool all = recorder_->take(buffer_, budget);
    write();
    if (!all) end(c, Ending::Limit);   // the size limit
}

void TraceSession::write() {
    if (!buffer_.empty()) file_->write(buffer_);
    buffer_.clear();
}

void TraceSession::end(sessions::SessionContext& c, Ending why) {
    if (!running()) return;
    if (why == Ending::NewMachine) recorder_->machineGone();
    else if (why != Ending::Limit) pump(c);   // what ran since the last piece
    if (!running()) return;                   // the pump reached the limit and ended it
    recorder_->end(buffer_);
    if (why == Ending::Limit) {
        // Of what waits, only the session's end goes in,
        // within the bytes the budget kept for it.
        const std::uint64_t n = recorder_->endBytes();
        if (buffer_.size() >= n) buffer_.erase(buffer_.begin(), buffer_.end() - static_cast<std::ptrdiff_t>(n));
        else buffer_.clear();
    }
    write();
    file_->finish(c,
                  why == Ending::Limit        ? OutputFile::Ending::Limit
                  : why == Ending::NewMachine ? OutputFile::Ending::NewMachine
                                              : OutputFile::Ending::Asked,
                  limitBytes());
    file_.reset();
    recorder_.reset();
    ofOperation_ = false;
    publish();
}

} // namespace calcu::debugger
