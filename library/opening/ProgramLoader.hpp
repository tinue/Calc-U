#pragma once
#include "applog/AppLog.hpp"
#include "machine/Machine.hpp"
#include "sessions/Payload.hpp"
#include "sessions/Value.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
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

// What one program image holds, for the preset section.
enum class ProgramForm {
    Empty,
    Listing,     // a BASIC listing (text)
    Tokenized,   // tokenized BASIC
    Code,        // machine code, with or without a header
    Other,       // anything else
};
struct ProgramClass {
    ProgramForm form = ProgramForm::Other;
    std::string words;   // Other: what it holds ("plain text")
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
    std::string newCommand, newNote;   // keeping BASIC off it; may be empty
    // The command that starts it, only where the file names where to start
    // (and its note); else "" and the note the guess the loader dares
    // (noStartGiven): nothing unsure is typed for the user.
    std::string callCommand, callNote;
    // How to start it in the program's own words (an assembly source's
    // `.usage` lines); where given, they stand in for the four above.
    std::vector<std::string> usage;
    std::vector<std::string> warnings;
    bool started = false;      // `run`: the starting command was typed
    bool same(const CodeLoadedReply& o) const { return toValue() == o.toValue(); }
    sessions::Value toValue() const override;
};

// Code whose file names no start: `callCommand`, the loader's guess at
// `firstByte`, goes into the note, the command is cleared.
void noStartGiven(CodeLoadedReply&, std::string_view firstByte);

// What was loaded and how to keep and start it, as the INSPECTOR shows it:
// "<name>: <summary>." and the advice, each part only where it has one,
// wrapped at kCodeLoadedColumns: the INSPECTOR's font shrinks to its
// widest line.
inline constexpr std::size_t kCodeLoadedColumns = 72;
std::vector<std::string> codeLoadedLines(std::string_view name, const CodeLoadedReply&);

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

// An assembly source assembled (the product's assembler, libsharpdx's
// cuasm_assemble): the files the `cuasm` program would write, by their
// absolute paths, nothing written.
struct AssembledFile {
    std::string path;
    ProgramBytes bytes;
};
struct AssemblyDiagnostic {
    std::string severity;   // "error", "warning"
    std::string file;       // absolute; empty: about the whole run
    int line = 0;           // 1-based; 0: none
    std::string message;
};
struct Assembly {
    bool ok = false;
    std::string rendered;   // the diagnostics (errors, warnings) as the `cuasm` program prints them
    std::vector<AssemblyDiagnostic> diagnostics;   // the same, one by one
    std::vector<AssembledFile> files;
    std::vector<std::string> usage;   // the source's `.usage` lines (how to start it), values filled in
    std::vector<std::string> machines;   // the source's `.machine` names ("pc1500a"); none: it names none
};
// What a preset sets for the assembly of its source: cuasm's -D, and
// --machine, --mem, --mem1, --mem2 in place of the source's `.machine`
// and slot directives.
struct AssemblySettings {
    std::vector<std::string> defines;   // "NAME=value"
    std::string machine;                // "pc1500a", "pc1500, pc1500a"; empty: the source's own
    std::array<std::string, 3> mem;     // .mem, .mem1, .mem2: "ce163f"; "none": no module; empty: the source's own
};
// A file by its absolute path (`/` between its parts); nullopt: no such file.
using SourceRead = std::function<std::optional<ProgramBytes>(const std::string& path)>;

// "<name>: <reason>", or the reason alone without a name.
std::string programRefusal(std::string_view name, const std::string& reason);

// A typed hex address: E030, &E030, $E030, 0xE030 (blanks around it
// ignored), at most &FFFF.
std::optional<std::uint32_t> parseHexAddress(std::string_view text);

// The argument `address` into `c` (blank: none); the refusal, else "".
std::string addressArg(const sessions::Value& args, CodeChoice& c);

class ProgramLoader {
public:
    // What the product takes beyond loading a file: a length for machine
    // code (the preset key `length:`, the argument `length`), and its own
    // arguments of machine code (codeChoice reads them; the harness offers
    // them as `<key>=<value>`).
    struct CodeOption {
        std::string key;      // "cpu"
        std::string values;   // for the usage text: "lh5803|z80"
    };
    struct Capabilities {
        bool takesLength = false;
        std::vector<CodeOption> codeOptions;
    };
    virtual Capabilities capabilities() const = 0;

    // What a file of this name opens as (the open part's file kinds).
    virtual ProgramKind kindOf(const ProgramBytes&, std::string_view name) const = 0;
    // The same for a file the user chose in Load Program…, which may take
    // more than a drop (Calc-U-1600: any headerless `.bin` as machine code,
    // which a drop takes only when it looks like code); by default kindOf.
    virtual ProgramKind kindOfChosen(const ProgramBytes& b, std::string_view name) const { return kindOf(b, name); }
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
    // The BASIC program in memory as listing lines (none: no program), for
    // the harness's `list-basic`; else the reason it can't be read.
    virtual std::variant<std::vector<std::string>, std::string> listBasic(machine::Machine&) const = 0;

    // What a call's arguments ask for machine code (`address` as the user
    // typed it, `length`, the product's own), or the reason they ask nothing
    // the product knows.
    virtual std::variant<CodeChoice, std::string> codeChoice(const sessions::Value& args) const = 0;
    // The one plan of machine code: refused, asking for an address, or where it goes.
    virtual CodePlanReply planCode(machine::Machine&, const ProgramBytes& image, const CodeChoice&) = 0;
    // Writes what the plan says, or refuses writing nothing.
    virtual std::variant<CodeLoaded, std::string> loadCode(machine::Machine&, const ProgramBytes& image,
                                                           const CodeChoice&) = 0;

    // Assembles the source at `path` (absolute) into the files of `formats`
    // (cuasm's -f: "load" the loadable file its `.machine` names), with its
    // debug info (`.dbg.json`) when `debug`, reading every file through
    // `read`, with `settings` (-D for the source's `NAME ?= …`, its
    // machine and modules). nullopt: the product has no assembler.
    virtual std::optional<Assembly> assemble(const std::string& path, std::string_view formats, bool debug,
                                             const SourceRead& read, const AssemblySettings& settings) const {
        (void)path, (void)formats, (void)debug, (void)read, (void)settings;
        return std::nullopt;
    }

protected:
    ~ProgramLoader() = default;
};

// The product's loader of a model: one for all of them, or one per machine
// family. Each outlives the parts.
using ProgramLoaderOf = std::function<ProgramLoader&(const machine::ModelId&)>;

// The loaders as the parts ask them: for a model a preset names, and for
// the machine that runs.
struct ProgramLoaders {
    ProgramLoaderOf forModel;
    std::function<machine::ModelId()> running;   // the start model before the first machine
    ProgramLoader& now() const { return forModel(running()); }
};

} // namespace calcu::opening
