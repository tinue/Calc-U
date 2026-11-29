#pragma once
#include "debugger/RunState.hpp"
#include "machine/Machine.hpp"
#include "sessions/SessionPart.hpp"
#include "sessions/Topics.hpp"
#include "settings/Paths.hpp"
#include <cstdint>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The trace session: one trace at a time, started by the step `trace:`, the command or a
// button, limited and ended by the library; what the records are is the
// product's (TraceRecorder).

namespace calcu::debugger {

// The product's record source, one per machine: what the next
// bytes of the file are. TraceSession writes them and keeps the size limit:
// it alone decides how much goes into the file.
class TraceRecorder {
public:
    virtual ~TraceRecorder() = default;
    // Turns the core's recording on; appends the header and the session start.
    virtual void begin(std::vector<std::uint8_t>& out) = 0;
    // Appends whole records of what ran since the last call, at most
    // `budget` bytes; false: more were waiting than the budget took.
    virtual bool take(std::vector<std::uint8_t>& out, std::uint64_t budget) = 0;
    virtual std::uint64_t endBytes() const = 0;   // the size of the session's end record
    // Appends the records still waiting and then the session's end record
    // (the last endBytes() bytes); turns the core's recording off.
    virtual void end(std::vector<std::uint8_t>& out) = 0;
    virtual std::string buttonFileName() const = 0;   // the name of a trace the button starts
    // The machine was replaced: the recorder may not touch its core again.
    virtual void machineGone() {}
};

struct TraceSetup {
    // The product's recorder for a machine; unset or nullptr: no traces.
    std::function<std::unique_ptr<TraceRecorder>(machine::Machine&)> recorder;
    // The trace folder as Paths::ensure(Folder::Traces) gives it, asked at
    // each trace start (the problem a phrase without its final period);
    // nullopt or unset: this host has none (the Web).
    std::function<std::optional<settings::Paths::Ensured>()> folder;
    // [trace] max-file-size-mb; zero or less, or unset: 50.
    std::function<long()> limitMb;
    // Without a folder, a trace is kept in memory and handed over with
    // KeepFile when a listener offers it; false: such a start fails.
    bool handOver = false;
};

// What an output file is called in its messages and how it is handed over.
struct OutputKind {
    const char* noun;        // "trace": "The trace t.bin reached the size limit …"
    const char* plural;      // "traces": "There is no folder for traces."
    const char* kind;        // what a page lists the file as
    const char* mediaType;
};
inline constexpr OutputKind kTraceOutput{"trace", "traces", "trace", "application/octet-stream"};

// The debugger's output files (the trace, the watch log, the coverage): a
// file in the trace folder, or memory handed over with KeepFile where the
// host has no folder and a listener takes it (the Web). Each keeps the
// trace's size limit, which its writer checks.
class OutputFile {
public:
    // `name` without a folder (the caller checked it), replacing a file of
    // that name; nullptr with the reason in `why` when it cannot be made.
    static std::unique_ptr<OutputFile> open(sessions::SessionContext&, const TraceSetup&, const OutputKind&,
                                            std::string name, std::string* why);
    void write(std::span<const std::uint8_t>);
    void write(const std::string& text) {
        write(std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()));
    }
    std::uint64_t bytes() const { return bytes_; }
    const std::string& name() const { return name_; }

    enum class Ending { Asked, Limit, NewMachine };
    // Closes it: a write that failed is an app log warning (and the
    // reason returned), the ending is told, memory is handed over.
    std::optional<std::string> finish(sessions::SessionContext&, Ending, std::uint64_t limitBytes);

private:
    OutputFile(const OutputKind& k, std::string name) : kind_(k), name_(std::move(name)) {}
    OutputKind kind_;
    std::string name_;
    bool memory_ = false;
    std::ofstream out_;
    std::vector<std::uint8_t> kept_;
    std::string problem_;   // why a write or the close failed, in the system's words
    std::uint64_t bytes_ = 0;
};

// The check of an output file's name: `refusal` when it has a folder or is empty.
std::optional<std::string> nameRefusal(const std::string& name, const char* refusal);

// The trace folder of a product's Paths, for TraceSetup::folder: the places
// and settings as they are at each call, the folder made and written once
// (Paths::ensure, which also asks the Swift frontend's iCloud).
std::function<std::optional<settings::Paths::Ensured>()> traceFolderOf(const settings::Paths&);

class TraceSession {
public:
    enum class Ending { Off, OperationEnded, NewMachine, Limit };

    explicit TraceSession(TraceSetup s) : setup_(std::move(s)) {}
    void setTopic(sessions::StateTopic* t);
    // A name with `/` or `\` is refused; a running trace ends first.
    // `name` empty with `button`: the product's name. The reason
    // when it does not start.
    std::optional<std::string> start(sessions::SessionContext&, std::string name, bool button, bool ofOperation);
    void end(sessions::SessionContext&, Ending);
    void pump(sessions::SessionContext&);   // after each piece of the gate
    bool running() const { return file_ != nullptr; }
    bool ofOperation() const { return ofOperation_; }
    std::string name() const { return file_ ? file_->name() : std::string(); }
    std::uint64_t limitBytes() const;
    const TraceSetup& setup() const { return setup_; }

private:
    void publish();
    void write();   // buffer_ into the file
    TraceSetup setup_;
    sessions::StateTopic* topic_ = nullptr;
    std::unique_ptr<TraceRecorder> recorder_;
    std::unique_ptr<OutputFile> file_;
    std::vector<std::uint8_t> buffer_;   // the recorder's bytes on their way to the file
    bool ofOperation_ = false;
};

// The check of a trace's name: the reason it is refused, or none.
inline std::optional<std::string> traceNameRefusal(const std::string& name) {
    return nameRefusal(name, "trace: takes a file name without a folder, or off.");
}

} // namespace calcu::debugger
