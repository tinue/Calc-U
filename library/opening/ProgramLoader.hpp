#pragma once
#include "applog/AppLog.hpp"
#include "machine/Machine.hpp"
#include "sessions/Operation.hpp"
#include "sessions/Payload.hpp"
#include "sessions/Value.hpp"
#include "typing/TypingEngine.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// A product's program loader: what loading a BASIC program or machine code
// means on its machines (what a file is, its BASIC pointers, its memory
// map, how code is kept from BASIC and started). The library brings
// everything around it: the file kinds of `open` (ProgramFileKind), the
// session's requests and commands (ProgramPart) and the preset section
// `program:` (ProgramSection), the same for every product that has a loader
// (LibraryPartsSetup::programLoader).
//
// Stateless: every call carries the file's bytes. A container of several
// programs (a cassette WAV) gives one of them by its number (`file`, from
// 1; 0 the first). Nothing is thrown: a refusal is a sentence without the
// file's name, which the caller puts in front (programRefusal).
// Single-threaded, on the session's thread.

namespace calcu::opening {

using ProgramBytes = std::vector<std::uint8_t>;

// What a file opens as: the names of the two file kinds.
enum class ProgramKind { None, Basic, MachineCode };
std::string_view programKindName(ProgramKind);   // "basic-program", "machine-code-program", ""

// What one program image holds, for the preset section and typing in.
enum class ProgramForm {
    Empty,
    Listing,     // a BASIC listing (text): loaded, or typed in
    Text,        // text that is no listing: typed in on request, never loaded
    Tokenized,   // tokenized BASIC: loaded only
    Code,        // machine code, with or without a header
    Other,       // anything else
};
struct ProgramClass {
    ProgramForm form = ProgramForm::Other;
    std::string words;   // Text, Other: what it holds ("plain text")
};

// What a file is: the reply of `program-kind`.
struct ProgramKindReply final : sessions::PayloadOf<ProgramKindReply> {
    static constexpr sessions::PayloadKind kKind{"program-kind"};
    std::string program;       // what the file opens as: programKindName
    std::string kind;          // the product's name of its format (Calc-U-1600: basic-listing, code-z80, headerless, …)
    std::string words;         // a file of no program format: what it holds
    std::string looksLike;     // headerless code: the processor it looks like, or ""
    bool damaged = false;
    bool hasHeader = false;
    std::string headerName;
    std::uint32_t loadAddress = 0;
    int bank = 0;
    std::uint64_t length = 0;
    std::uint32_t start = 0;   // 0: none
    std::vector<std::string> tapeFiles;      // a container's programs, in order
    std::vector<std::string> tapeKinds;      // the format of each, as `kind`
    std::vector<std::string> tapePrograms;   // what each opens as, as `program`
    bool same(const ProgramKindReply& o) const { return toValue() == o.toValue(); }
    sessions::Value toValue() const override;
};

// Where machine code goes: the reply of `code-plan`, for the address dialog.
struct CodePlanReply final : sessions::PayloadOf<CodePlanReply> {
    static constexpr sessions::PayloadKind kKind{"code-plan"};
    std::string refusal;       // empty: the plan holds
    bool needsAddress = false;
    std::string proposed;      // the address proposed in the dialog, or ""
    std::string placeholder;   // the field's hint ("hex, e.g. &C0C5")
    std::uint64_t length = 0;
    std::string cpu;           // where a machine has two processors: the one assumed, else ""
    std::string cpuNote;
    std::string where;         // the place the code would go, or its warning
    bool same(const CodePlanReply& o) const { return toValue() == o.toValue(); }
    sessions::Value toValue() const override;
};

// What was loaded and how to keep and start it: the reply of `load-code`.
struct CodeLoadedReply final : sessions::PayloadOf<CodeLoadedReply> {
    static constexpr sessions::PayloadKind kKind{"code-loaded"};
    std::string summary;
    std::string range;
    std::string area;          // a machine with memory areas: the area, else ""
    int bank = 0;
    std::string newCommand, newNote, callCommand, callNote;   // keeping BASIC off it, starting it; may be empty
    std::vector<std::string> warnings;
    bool started = false;      // `run`: the starting command was typed
    bool same(const CodeLoadedReply& o) const { return toValue() == o.toValue(); }
    sessions::Value toValue() const override;
};

// What a caller gives for machine code by hand.
struct CodeChoice {
    std::optional<std::uint32_t> address;
    std::optional<std::size_t> length;
    std::string processor;   // headerless code where a machine has two processors (Calc-U-1600: lh5803, z80)
};

struct CodeLoaded {
    CodeLoadedReply reply;
    std::string startCommand;   // what starts it when the file says to (`run`, a preset), else ""
};

// Typing a listing in.
struct TypedIn {
    bool ok = false;
    std::string error;                        // !ok
    std::vector<std::string> rejectedLines;   // the lines the machine did not store
};
// The sentence of a listing that was not typed in: the error, the lines
// not stored in quotes, a full stop, a capital first letter.
std::string typedInReason(const TypedIn&);

// "<name>: <reason>", or the reason alone without a name.
std::string programRefusal(std::string_view name, const std::string& reason);

class ProgramLoader {
public:
    // What the product takes beyond loading a file: typing a listing in
    // (`type-basic`, the preset keys `text:` and `typed:`) and a length for
    // machine code (the preset key `length:`, the argument `length`).
    struct Capabilities {
        bool typesIn = false;
        bool takesLength = false;
    };
    virtual Capabilities capabilities() const = 0;

    // What a file of this name opens as (the open part's file kinds).
    virtual ProgramKind kindOf(const ProgramBytes&, std::string_view name) const = 0;
    // What a file is, for `program-kind` (`program` by kindOf).
    virtual ProgramKindReply describe(const ProgramBytes&, std::string_view name) const = 0;
    // The program `file` of a container (from 1; 0 the first), or the file
    // itself; else the reason.
    virtual std::variant<ProgramBytes, std::string> image(const ProgramBytes&, int file) const = 0;
    // What an image (or a whole file) holds.
    virtual ProgramClass classify(const ProgramBytes&) const = 0;

    // Loads BASIC at once; "" when loaded, else the reason, nothing written.
    // Warnings go into the app log.
    virtual std::string loadBasic(machine::Machine&, const ProgramBytes& image, applog::AppLog&) = 0;
    // A listing typed in on the machine; only with Capabilities::typesIn.
    virtual sessions::Task<TypedIn> typeIn(sessions::OperationContext&, typing::TypingEngine&, machine::Machine&,
                                           std::string listing) = 0;

    // What a call's arguments ask for machine code (`address` as the user
    // typed it, `length`, the product's own), or the reason they ask nothing
    // the product knows.
    virtual std::variant<CodeChoice, std::string> codeChoice(const sessions::Value& args) const = 0;
    // The one plan of machine code: refused, asking for an address, or where it goes.
    virtual CodePlanReply planCode(machine::Machine&, const ProgramBytes& image, const CodeChoice&) = 0;
    // Writes what the plan says, or refuses writing nothing.
    virtual std::variant<CodeLoaded, std::string> loadCode(machine::Machine&, const ProgramBytes& image,
                                                           const CodeChoice&) = 0;

protected:
    ~ProgramLoader() = default;
};

} // namespace calcu::opening
