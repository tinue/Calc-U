#pragma once
#include "opening/FileKind.hpp"
#include "opening/ProgramLoader.hpp"
#include "sessions/Payload.hpp"
#include "sessions/Topics.hpp"
#include <cstdint>
#include <string>
#include <vector>

// The two file kinds of a product with a program loader, `basic-program`
// and `machine-code-program`: the content decides (ProgramLoader::kindOf),
// never the name alone, so both take every name for a drag.
//
// What follows: in the harness the kind loads the file at once (a
// container's first program; code without the address it needs is
// refused). By every way with a window it appends to the stream topic
// `program-opened`, and the frontend runs the flow of File ▸ Load BASIC
// Program… or Load Machine Code… on it, without their file dialog (the
// frontend asks which program of a container, and the address).

namespace calcu::opening {

inline const sessions::TopicName kProgramOpenedTopic{"program-opened"};

// A program file opened by a way with a window: its name, bytes and kind,
// and its path where the host has it.
struct ProgramOpenedPayload final : sessions::PayloadOf<ProgramOpenedPayload> {
    static constexpr sessions::PayloadKind kKind{"program-opened"};
    std::string name;
    std::string kind;   // programKindName
    std::vector<std::uint8_t> bytes;
    std::string path;   // empty: none
    bool same(const ProgramOpenedPayload& o) const {
        return name == o.name && kind == o.kind && bytes == o.bytes && path == o.path;
    }
    sessions::Value toValue() const override;
};

class ProgramFileKind final : public FileKind {
public:
    ProgramFileKind(ProgramKind which, ProgramLoader& loader) : which_(which), loader_(loader) {}
    std::string_view name() const override { return programKindName(which_); }
    bool takesName(std::string_view) const override { return true; }
    bool takes(const OpenedFile&) const override;
    sessions::CommandOutcome open(const OpenedFile&, Way, sessions::SessionContext&) override;
    // The topic of a program file opened (ProgramPart sets it at attach).
    void setTopic(sessions::StreamTopic* topic) { topic_ = topic; }

private:
    ProgramKind which_;
    ProgramLoader& loader_;
    sessions::StreamTopic* topic_ = nullptr;
};

} // namespace calcu::opening
