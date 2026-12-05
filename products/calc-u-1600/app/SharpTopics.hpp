#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "roms/Lookup.hpp"
#include "sessions/LibraryTopics.hpp"
#include "sessions/Messages.hpp"
#include "sessions/Payload.hpp"

// Calc-U-1600's topics, commands and requests on the library's app session.
// The control state, the model and the builds are the library's topics.
// What is the product's own: `c1600.serial-links` (the serial link files);
// the tape counter is the media part's `tape-counter` (media/Cassette). `roms-missing` is the ROM lookup's topic; its
// payload lives here until a second product sends it.

namespace cu1600 {

namespace topics {
inline const calcu::sessions::TopicName kSerialLinks{"c1600.serial-links"};
} // namespace topics

// The serial port files: the PC-1600's RS-232C and the CE-158's port.
inline constexpr const char* kRs232cLinkFile = "calcu1600-rs232c.serial";
inline constexpr const char* kCe158LinkFile = "calcu1600-ce158.serial";
// The file of a port as the harness names it ("ce158", else the RS-232C).
inline const char* serialLinkFile(const std::string& port) { return port == "ce158" ? kCe158LinkFile : kRs232cLinkFile; }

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

// The serial port files.
struct SerialLinksPayload final : calcu::sessions::PayloadOf<SerialLinksPayload> {
    static constexpr calcu::sessions::PayloadKind kKind{"c1600.serial-links"};
    std::string rs232c, ce158;   // the path a client opens, empty while there is none
    std::uint64_t moves = 0;
    bool same(const SerialLinksPayload& o) const { return rs232c == o.rs232c && ce158 == o.ce158 && moves == o.moves; }
    calcu::sessions::Value toValue() const override;
};

} // namespace cu1600
