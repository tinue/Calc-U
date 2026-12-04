// The media commands: `media` (the topic `media` as `state` gives it), `media import
// <file>`, `media export <kind> <name> <path>` and `media delete <kind>
// <name>`; `tape record <file.wav>` and `tape status` (the cassette). The media steps (`test-disk { name: Work }`, `eject disk`,
// `saveas { … }`) are preset commands (StepDef::command), sent as
// `run-step`. A product without kinds of medium has no topic `media`: the
// commands are refused.
#include "harness/Commands.hpp"
#include "harness/HarnessHost.hpp"
#include "harness/Product.hpp"
#include "files/Files.hpp"
#include "media/Cassette.hpp"
#include "sessions/LibraryTopics.hpp"
#include "media/MediaPart.hpp"
#include "media/MediaPlace.hpp"
#include "peripherals/TapeDeck.hpp"
#include "media/Shelf.hpp"
#include "settings/AtomicFile.hpp"
#include <cstdio>
#include <filesystem>
#include <sstream>

namespace calcu::harness {

namespace {

std::string joined(const std::vector<std::string>& w, std::size_t from, std::size_t to) {
    std::string out;
    for (std::size_t i = from; i < to && i < w.size(); ++i) out += (out.empty() ? "" : " ") + w[i];
    return out;
}

Reply mediaCmd(CommandContext& c, media::MediaPart* part) {
    static const char* kUsage = "usage: media | media import <file> | media export <kind> <name> <path> | media delete <kind> <name>";
    if (part->kinds().empty()) return refusedReply(std::string(c.host.product().name()) + " has no media.");
    const auto w = words(c.line.argText);
    if (w.empty()) {   // the topic, read again first
        c.host.command(sessions::Command{media::kRefreshCommand, {}});
        const auto t = c.host.readTopic(media::kMediaTopic.value);
        if (!t || !t->state) return refusedReply("The session gave no media.");
        Value v = Value::object();
        v.set("topic", media::kMediaTopic.value);
        v.set("shape", "state");
        v.set("state", fromSession(t->state->toValue()));
        return doneReply(std::move(v), {payloadText(t->state)});
    }
    if (w[0] == "import" && w.size() >= 2) {
        sessions::Value::Array paths{sessions::Value(joined(w, 1, w.size()))};
        return fromSessionReply(c.host.command(
            sessions::Command{media::kImportCommand, sessions::Value::object({{"paths", sessions::Value(std::move(paths))}})}));
    }
    if (w[0] == "delete" && w.size() >= 3)   // the command is the confirmation
        return fromSessionReply(c.host.command(sessions::Command{
            media::kDeleteCommand, sessions::Value::object({{"kind", w[1]}, {"name", joined(w, 2, w.size())}, {"confirmed", true}})}));
    if (w[0] == "export" && w.size() >= 4) {   // a medium with companion files (a tape): its files side by side
        const media::KindDecl* k = part->kind(w[1]);
        if (!k) return refusedReply("There is no kind of medium " + w[1] + ".");
        std::string reason;
        const auto files = part->exportFiles(*k, joined(w, 2, w.size() - 1), &reason);
        if (!files) return refusedReply(reason);
        const std::string path = w.back();
        const std::string dir = media::folderOfPath(path);
        for (std::size_t i = 0; i < files->size(); ++i) {
            const std::string target = i == 0 ? path : media::joinFile(dir, (*files)[i].relativePath);
            const auto r = settings::writeFileAtomically(target, (*files)[i].bytes);
            if (!r.ok) return refusedReply("Cannot write " + target + ": " + r.problem);
        }
        Value v = Value::object();
        v.set("path", path);
        return doneReply(std::move(v));
    }
    return refusedReply(kUsage);
}

// ── tape ────────────────────────────────────────────────────────────────

// The recording of `tape record <path>`: the tape's sound alone, as a WAV at
// the path; no cassette definition.
class RecordingCodec final : public media::MediumCodec {
public:
    media::ReadOutcome read(const std::string&, const Companion&) const override {
        media::ReadOutcome r;
        r.problem = "A recording is only written.";
        return r;
    }
    std::vector<media::FileOut> write(const Write& w, std::string& problem) const override {
        const auto* tape = dynamic_cast<const media::TapeContent*>(w.content.get());
        if (!tape) {
            problem = "It is not a cassette.";
            return {};
        }
        return {media::FileOut{"", std::string(tape->wav.begin(), tape->wav.end())}};
    }
};

const media::KindDecl& recordingKind() {
    static const RecordingCodec codec;
    static const media::KindDecl k = [] {
        media::KindDecl d;
        d.id = "cassette-recording";
        d.label = "cassette recording";
        d.suffix = ".wav";
        d.codec = &codec;
        return d;
    }();
    return k;
}

const char* const kNoCassette = "The machine has no cassette recorder.";

bool hasCassette(machine::Machine& m) {
    for (const auto& e : m.capabilities(media::MediaPlace::kKind))
        if (auto* p = machine::capabilityAs<media::MediaPlace>(m, e.id); p && p->id().value == media::kCassettePlace)
            return true;
    return false;
}

std::string seconds(double s) {
    char b[40];
    std::snprintf(b, sizeof b, "%.9f", s);
    return b;
}

Reply tapeCmd(CommandContext& c, media::MediaPart* part) {
    using TapeDeck = peripherals::TapeDeck;
    const std::vector<std::string> w = words(c.line.argText);
    sessions::SessionContext& ctx = c.host.session().context();
    machine::Machine* m = ctx.machine();
    if (!m) return refusedReply(sessions::kNoMachine);
    if (w.size() == 1 && w[0] == "status") {
        const auto* deck = machine::first<peripherals::TapeDeckAccess>(*m);
        if (!deck) return refusedReply(kNoCassette);
        const TapeDeck::Status s = deck->status();
        const char* mode = s.mode == TapeDeck::Mode::Play ? "playing" : s.mode == TapeDeck::Mode::Record ? "recording" : "empty";
        std::vector<std::string> lines;
        if (s.mode == TapeDeck::Mode::Play) lines.push_back("cassette: playing " + seconds(s.position) + " of " + seconds(s.length));
        else if (s.mode == TapeDeck::Mode::Record) lines.push_back("cassette: recording " + seconds(s.length));
        else lines.push_back("cassette: empty");
        lines.push_back(std::string("motor: ") + (s.motor ? "on" : "off"));
        Value v = Value::object();
        v.set("cassette", mode);
        v.set("position", seconds(s.position));
        v.set("length", seconds(s.length));
        v.set("motor", s.motor);
        return doneReply(std::move(v), std::move(lines));
    }
    if (w.size() != 2 || w[0] != "record") return refusedReply("usage: tape record <file.wav> | tape status");
    if (!hasCassette(*m)) return refusedReply(kNoCassette);
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path target = fs::absolute(files::toPath(w[1]), ec);
    media::Binding b;
    b.kind = &recordingKind();
    b.name = files::fromPathNative(target.filename());
    b.origin = media::Origin::Saved;
    b.isTemplate = false;   // an instance: written each time the motor stops and at eject
    b.path = files::fromPathNative(target);
    // A tape in the cassette is written as the media part writes it and
    // taken out first; a new, empty tape records.
    part->eject(ctx, media::kCassetteWord);
    if (std::optional<std::string> refused = part->insert(ctx, media::kCassetteWord, std::move(b), media::blankTape(), 0))
        return refusedReply(*refused);
    return doneReply();
}

} // namespace

void addMediaCommands(CommandRegistry& r, media::MediaPart& media) {
    media::MediaPart* part = &media;
    r.add("media", [part](CommandContext& c) { return mediaCmd(c, part); },
          "media [import|export|delete …]  the media topic; import a file; export or delete a saved medium");
    r.add("tape", [part](CommandContext& c) { return tapeCmd(c, part); },
          "tape record <file.wav> | tape status  record the cassette into a WAV; the tape counter");
}

} // namespace calcu::harness
