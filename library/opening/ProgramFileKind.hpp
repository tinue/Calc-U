#pragma once
#include "opening/FileKind.hpp"
#include "opening/ProgramLoader.hpp"
#include "sessions/Payload.hpp"
#include "sessions/Topics.hpp"
#include <cstdint>
#include <string>
#include <vector>

// The file kinds of a product with a program loader, `basic-program` and
// `machine-code-program`: the content decides (ProgramLoader::kindOf),
// never the name alone, so both take every name for a drag. After them
// `assembly-source`: a `.asm` file that is neither.
//
// What follows: in the harness the kind loads the file at once (a
// container's first program; code without the address it needs is
// refused). By every way with a window it appends to the stream topic
// `program-opened`, and the frontend runs the flow of its kind on it, as
// after File ▸ Load Program… (the frontend asks which program of a
// container, and the address).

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
    // An assembly source's `.usage` lines: the frontend hands them to
    // `load-code`, whose advice they become.
    std::vector<std::string> usage;
    bool same(const ProgramOpenedPayload& o) const {
        return name == o.name && kind == o.kind && bytes == o.bytes && path == o.path && usage == o.usage;
    }
    sessions::Value toValue() const override;
};

class ProgramFileKind final : public FileKind {
public:
    ProgramFileKind(ProgramKind which, const ProgramLoaders& loaders) : which_(which), loaders_(loaders) {}
    std::string_view name() const override { return programKindName(which_); }
    bool takesName(std::string_view) const override { return true; }
    bool takes(const OpenedFile&) const override;
    bool takesChosen(const OpenedFile&) const override;   // by the loader's kindOfChosen
    sessions::CommandOutcome open(const OpenedFile&, Way, sessions::SessionContext&) override;
    // The same with how to start it in the program's own words (an
    // assembly source's `.usage` lines).
    sessions::CommandOutcome open(const OpenedFile&, Way, sessions::SessionContext&, std::vector<std::string> usage);
    // The topic of a program file opened (ProgramPart sets it at attach).
    void setTopic(sessions::StreamTopic* topic) { topic_ = topic; }

private:
    ProgramKind which_;
    const ProgramLoaders& loaders_;   // the running machine's is asked
    sessions::StreamTopic* topic_ = nullptr;
};

// An assembly source (a name that ends in `.asm`, the loader taking it for
// no program): assembled into the loadable file of its `.machine`
// (AssemblySource.hpp), which then opens as that file would, by the kind
// the loader takes it for; a source that does not assemble is refused with
// cuasm's diagnostics.
class AssemblySourceKind final : public FileKind {
public:
    AssemblySourceKind(const ProgramLoaders& loaders, ProgramFileKind& basic, ProgramFileKind& code)
        : loaders_(loaders), basic_(basic), code_(code) {}
    std::string_view name() const override { return "assembly-source"; }
    bool takesName(std::string_view lowerName) const override;
    bool takes(const OpenedFile&) const override;
    sessions::CommandOutcome open(const OpenedFile&, Way, sessions::SessionContext&) override;

private:
    const ProgramLoaders& loaders_;   // the running machine's is asked
    ProgramFileKind& basic_;
    ProgramFileKind& code_;
};

} // namespace calcu::opening
