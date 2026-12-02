#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "Tape/TapeDeck.hpp"
#include "roms/Lookup.hpp"
#include "sessions/LibraryTopics.hpp"
#include "sessions/Messages.hpp"
#include "sessions/Payload.hpp"

// Calc-U-1600's topics, commands and requests on the library's app session.
// The control state, the model and the builds are the library's topics.
// What is the product's own: `c1600.tape-counter` (the tape counter), `c1600.serial-links` (the serial
// link files). `roms-missing` is the ROM lookup's topic; its
// payload lives here until a second product sends it.

namespace cu1600 {

namespace topics {
inline const calcu::sessions::TopicName kTapeCounter{"c1600.tape-counter"};
inline const calcu::sessions::TopicName kSerialLinks{"c1600.serial-links"};
} // namespace topics

// The commands. Those that start an operation are marked (op). Arguments in
// braces. The start, the model and variant switches, attach, detach, Reset
// and Cold boot are the library's machine control's (`start`, `model`, `variant`, `attach`,
// `detach`, `reset`, `cold-boot`; startup/StartupPart.hpp), presets the preset loader's
// (`load-preset`, `preset-list`; presets/PresetsPart.hpp), the program
// loading the library's program part's (`program-kind`, `code-plan`,
// `load-basic`, `load-code`; opening/ProgramPart.hpp, over
// app/SharpProgramLoader). These need the
// product's data, each one plug change:
namespace commands {
inline const calcu::sessions::CommandName& kStart = calcu::sessions::kStartCommand;                       // (op) {model?, preset?}
inline const calcu::sessions::CommandName kCE1600PVariant{"c1600.ce1600p-variant"};      // (op) {version: old|new}
} // namespace commands

// The tape counter with the name of the tape in. The media themselves are
// the media part's topic `media`, the lamps (the CE-1600F's, the tape's
// motor) its `media-activity`.
// toValue: {tapeMode ("play", "record", ""), tapeSeconds, tapeLength,
// tapeFile, tapeEmpty, tapeCounter, tapeTip}, as the Web page draws it.
struct TapeCounterPayload final : calcu::sessions::PayloadOf<TapeCounterPayload> {
    static constexpr calcu::sessions::PayloadKind kKind{"c1600.tape-counter"};
    TapeDeck::Status tape;   // the counter: position while playing, length while recording
    std::string tapeName;    // the tape in the cassette, "" none
    // By what is shown: whole seconds, so a running tape sends once a second.
    bool same(const TapeCounterPayload& o) const {
        return tape.mode == o.tape.mode && int(tape.position) == int(o.tape.position) &&
               int(tape.length) == int(o.tape.length) && tapeName == o.tapeName;
    }
    calcu::sessions::Value toValue() const override;
    // The cassette's counter as every GUI shows it: "0:00" without a
    // cassette (dimmed), "▶ m:ss" playing (the position), "● m:ss"
    // recording (the length); its tooltip.
    bool tapeEmpty() const { return tape.mode == TapeDeck::Mode::Empty; }
    std::string tapeCounter() const;
    std::string tapeTip() const;
};

// The serial port files.
struct SerialLinksPayload final : calcu::sessions::PayloadOf<SerialLinksPayload> {
    static constexpr calcu::sessions::PayloadKind kKind{"c1600.serial-links"};
    std::string rs232c, ce158;   // the path a client opens, empty while there is none
    std::uint64_t moves = 0;
    bool same(const SerialLinksPayload& o) const { return rs232c == o.rs232c && ce158 == o.ce158 && moves == o.moves; }
    calcu::sessions::Value toValue() const override;
};

} // namespace cu1600
