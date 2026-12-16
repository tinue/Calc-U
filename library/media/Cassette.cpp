#include "media/Cassette.hpp"

#include <cstdio>

#include "files/Files.hpp"
#include "formats/Wav.hpp"
#include "formats/Yaml.hpp"
#include "media/Header.hpp"

namespace calcu::media {

namespace {

using TapeDeck = peripherals::TapeDeck;

struct CassetteDefinition {
    std::string name, description, insertNotice, audio;
    bool isTemplate = false;
    int menuSort = 0;
};

std::optional<CassetteDefinition> cassetteDefinition(const std::string& text, std::string* error) {
    formats::YamlNode root;
    if (!formats::parseYaml(text, &root, error)) return std::nullopt;
    Header header;
    if (!readHeader(root, {"cassette", "cassette definition", 1, "cassette-name", {"audio", "position"}}, &header, error))
        return std::nullopt;
    CassetteDefinition t;
    t.name = header.name;
    t.description = header.description;
    t.insertNotice = header.insertNotice;
    t.isTemplate = header.isTemplate;
    t.menuSort = header.menuSort;
    const auto* a = root.find("audio");
    const auto* file = a && a->isMap() ? a->find("file") : nullptr;
    if (!file || !a->requireOnlyKeys({"file"}, error) || !file->asString(&t.audio, error) || t.audio.empty()) {
        *error = "'audio' must be { file: <sound file> }";
        return std::nullopt;
    }
    if (const auto* p = root.find("position")) {   // reserved: 0
        long pos = -1;
        if (!p->asInt(&pos, error) || pos != 0) {
            *error = "'position' is reserved and must be 0";
            return std::nullopt;
        }
    }
    return t;
}

} // namespace

std::shared_ptr<const TapeContent> blankTape() {
    return std::make_shared<TapeContent>(formats::wavMono16Bytes({}, TapeDeck::kRecordSampleRate));
}

// ── The place ───────────────────────────────────────────────────────────

MediaPlace::Inserted CassettePlace::insert(Content c, int) {
    auto tape = std::dynamic_pointer_cast<const TapeContent>(c);
    if (!tape) return {false, "That is not a cassette."};
    formats::WavData wav;
    std::string error;
    if (!formats::readWavBytes(tape->wav, wav, error)) return {false, "The tape's sound cannot be read: " + error + "."};
    if (wav.samples.empty()) {
        deck_.armRecord({});   // a blank tape records; the place keeps the sound
        played_.reset();
        return {};
    }
    deck_.loadForPlay(wav.samples, wav.sampleRate);
    played_ = std::move(tape);
    return {};
}

Content CassettePlace::eject() {
    Content held = content();
    deck_.eject();
    played_.reset();
    return held;
}

std::optional<int> CassettePlace::side() const {
    if (deck_.mode() == TapeDeck::Mode::Empty) return std::nullopt;
    return 0;
}

Content CassettePlace::content() const {
    switch (deck_.mode()) {
        case TapeDeck::Mode::Empty: return nullptr;
        case TapeDeck::Mode::Play: return played_;
        case TapeDeck::Mode::Record: break;
    }
    return std::make_shared<TapeContent>(formats::wavMono16Bytes(deck_.recording(), TapeDeck::kRecordSampleRate));
}

std::uint64_t CassettePlace::revision() const {
    return deck_.mode() == TapeDeck::Mode::Record ? deck_.recording().size() : 0;
}

// ── The codec ───────────────────────────────────────────────────────────

ReadOutcome CassetteCodec::read(const std::string& bytes, const Companion& companion) const {
    std::string error;
    const auto t = cassetteDefinition(bytes, &error);
    if (!t) return ReadOutcome::unreadableFor(error);
    const auto wav = companion ? companion(t->audio) : std::nullopt;
    if (!wav) return ReadOutcome::unreadableFor("its sound file " + t->audio + " is missing");
    std::vector<std::uint8_t> sound(wav->begin(), wav->end());
    formats::WavData decoded;
    if (!formats::readWavBytes(sound, decoded, error))
        return ReadOutcome::unreadableFor("its sound file " + t->audio + ": " + error);
    ReadOutcome r;
    r.status = ReadOutcome::Status::Read;
    r.info.formatVersion = 1;
    r.info.name = t->name;
    r.info.description = t->description;
    r.info.insertNotice = t->insertNotice;
    r.info.isTemplate = t->isTemplate;
    r.info.menuSort = t->menuSort;
    r.info.companions = {t->audio};
    r.info.content = std::make_shared<TapeContent>(std::move(sound));
    return r;
}

std::vector<FileOut> CassetteCodec::write(const Write& w, std::string& problem) const {
    const auto* tape = dynamic_cast<const TapeContent*>(w.content.get());
    if (!tape) {
        problem = "It is not a cassette.";
        return {};
    }
    if (!writableName(w.name, "cassette", problem)) return {};
    // A definition written again keeps its sound file's path; a copy (Name &
    // Save) gets its WAV beside it, named after its file.
    std::string description, insertNotice, audio = w.fileStem + ".wav";
    if (w.source) {
        std::string error;
        if (const auto t = cassetteDefinition(*w.source, &error)) {
            description = t->description;
            insertNotice = t->insertNotice;
            if (t->name == w.name) audio = t->audio;
        }
    }
    std::string text = headerText(
        {product_ + " cassette", "cassette", 1, "cassette-name", w.name, description, insertNotice, w.asTemplate, w.savedAt});
    text += "audio: { file: " + quotedScalar(audio) + " }\nposition: 0\n";
    return {FileOut{"", text}, FileOut{audio, std::string(tape->wav.begin(), tape->wav.end())}};
}

KindDecl cassetteKind(const CassetteCodec& codec, std::string bundledFolder) {
    KindDecl k;
    k.id = kCassetteKind;
    k.label = "cassette";
    k.suffix = kCassetteSuffix;
    k.companionSuffixes = {".wav"};   // its sound, beside it
    k.folder = settings::Folder::Cassettes;
    k.bundledFolder = std::move(bundledFolder);
    k.codec = &codec;
    k.words = PresetWords{kCassetteWord, "", kCassetteWord, "", false};
    return k;
}

std::string bundledCassettes(const std::string& dataFolder) {
    return dataFolder.empty() ? std::string(kBundledCassettesFolder) : dataFolder + "/" + kBundledCassettesFolder;
}

// ── The tape counter ────────────────────────────────────────────────────

sessions::Value TapeCounterPayload::toValue() const {
    const char* mode = tape.mode == TapeDeck::Mode::Play ? "play" : tape.mode == TapeDeck::Mode::Record ? "record" : "";
    return sessions::Value::object({{"tapeMode", mode},
                                    {"tapeSeconds", static_cast<int>(tape.position)},
                                    {"tapeLength", static_cast<int>(tape.length)},
                                    {"tapeFile", tapeName},
                                    {"tapeEmpty", tapeEmpty()},
                                    {"tapeCounter", tapeCounter()},
                                    {"tapeTip", tapeTip()}});
}

std::string TapeCounterPayload::tapeCounter() const {
    if (tapeEmpty()) return "0:00";
    const bool recording = tape.mode == TapeDeck::Mode::Record;
    const int s = static_cast<int>(recording ? tape.length : tape.position);
    char time[16];
    std::snprintf(time, sizeof time, "%d:%02d", s / 60, s % 60);
    return std::string(recording ? "● " : "▶ ") + time;
}

std::string TapeCounterPayload::tapeTip() const {
    if (tape.mode == TapeDeck::Mode::Play) return "Playing " + tapeName;
    if (tape.mode == TapeDeck::Mode::Record) return "Recording onto " + tapeName;
    return "No cassette";
}

} // namespace calcu::media
