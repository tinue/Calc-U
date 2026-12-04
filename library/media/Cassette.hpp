#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "machine/ProductData.hpp"
#include "media/Kind.hpp"
#include "media/MediaPlace.hpp"
#include "peripherals/TapeDeck.hpp"
#include "sessions/Messages.hpp"
#include "sessions/Payload.hpp"

// The cassette (docs/formats/media.md §3): a tape's sound as a WAV beside its
// `.cassette.yaml`, in the cassette folder. The recorder that plays and
// records it is a TapeDeck (peripherals/TapeDeck.hpp) behind an interface of
// the machine (the PC-1500's CE-150, the PC-1600's CE-1600P, the PC-1403's
// CE-126P); its place is `cassette-recorder`, the place word `cassette`.

namespace calcu::media {

inline constexpr const char* kCassetteKind = "cassette";
inline constexpr const char* kCassetteSuffix = ".cassette.yaml";
inline constexpr const char* kCassettePlace = "cassette-recorder";
inline constexpr const char* kCassetteWord = "cassette";

// A cassette: the bytes of its tape's sound file (WAV). A tape without a
// sample is blank: inserted, it records ("new tape to record"); one with
// samples plays.
class TapeContent final : public machine::ProductData {
public:
    explicit TapeContent(std::vector<std::uint8_t> w) : wav(std::move(w)) {}
    std::vector<std::uint8_t> wav;
};

// A blank tape: a WAV without a sample.
std::shared_ptr<const TapeContent> blankTape();

// The cassette recorder's place. Recording onto a blank tape keeps the sound
// in the place; it is written each time the motor stops and when the tape
// leaves (writesWhenAsked). It waits for a medium while the machine's tape
// loader waits for an edge the cassette does not give (`awaited`).
class CassettePlace final : public MediaPlace {
public:
    CassettePlace(peripherals::TapeDeck& deck, std::function<bool()> awaited)
        : deck_(deck), awaited_(std::move(awaited)) {}
    machine::MediaPlaceId id() const override { return machine::MediaPlaceId{kCassettePlace}; }
    Inserted insert(Content, int side) override;
    Content eject() override;
    std::optional<int> side() const override;
    Content content() const override;
    std::uint64_t revision() const override;
    bool waitsForMedium() const override { return awaited_(); }
    bool takeWriteNow() override { return deck_.takeStopped(); }
    bool writesWhenAsked() const override { return true; }
    bool active() const override { return deck_.status().motor; }   // the lamp: the motor runs

    /// The machine state: the tape in play mode as it came. The deck is the
    /// machine's own record.
    template <class Io>
    void stateIo(Io& io) {
        bool has = played_ != nullptr;
        std::vector<std::uint8_t> wav;
        if (has && !Io::kRestoring) wav = played_->wav;
        io(has)(wav);
        if constexpr (Io::kRestoring) played_ = has ? std::make_shared<const TapeContent>(std::move(wav)) : nullptr;
    }

private:
    peripherals::TapeDeck& deck_;
    std::function<bool()> awaited_;
    std::shared_ptr<const TapeContent> played_;   // the tape in play mode, as it came
};

// The kind's codec: `.cassette.yaml` version 1 with its WAV beside it.
// `product` names the writer in the comment line ("Calc-U-1403").
class CassetteCodec final : public MediumCodec {
public:
    explicit CassetteCodec(std::string product) : product_(std::move(product)) {}
    ReadOutcome read(const std::string& bytes, const Companion& companion) const override;
    std::vector<FileOut> write(const Write&, std::string& problem) const override;

private:
    std::string product_;
};

// The kind `cassette` (the preset word `cassette`, the cassette folder), its
// bundled templates (the Blank tape) in `bundledFolder`.
KindDecl cassetteKind(const CassetteCodec&, std::string bundledFolder);

// The library's bundled Blank tape lies in `cassettes/` of an app's or a Web
// page's bundled data, as the floppies do (library/media/cassettes).
inline constexpr const char* kBundledCassettesFolder = "cassettes";
std::string bundledCassettes(const std::string& dataFolder);

// ── The tape counter ────────────────────────────────────────────────────

// The topic `tape-counter`, which the media part keeps where a product has
// the kind `cassette`: the counter with the name of the tape in.
// toValue: {tapeMode ("play", "record", ""), tapeSeconds, tapeLength,
// tapeFile, tapeEmpty, tapeCounter, tapeTip}.
inline const sessions::TopicName kTapeCounterTopic{"tape-counter"};

struct TapeCounterPayload final : sessions::PayloadOf<TapeCounterPayload> {
    static constexpr sessions::PayloadKind kKind{"tape-counter"};
    peripherals::TapeDeck::Status tape;   // the counter: position while playing, length while recording
    std::string tapeName;                 // the tape in the cassette, "" none
    // By what is shown: whole seconds, so a running tape sends once a second.
    bool same(const TapeCounterPayload& o) const {
        return tape.mode == o.tape.mode && int(tape.position) == int(o.tape.position) &&
               int(tape.length) == int(o.tape.length) && tapeName == o.tapeName;
    }
    sessions::Value toValue() const override;
    // The counter as every GUI shows it: "0:00" without a cassette (dimmed),
    // "▶ m:ss" playing (the position), "● m:ss" recording (the length); its
    // tooltip.
    bool tapeEmpty() const { return tape.mode == peripherals::TapeDeck::Mode::Empty; }
    std::string tapeCounter() const;
    std::string tapeTip() const;
};

} // namespace calcu::media
