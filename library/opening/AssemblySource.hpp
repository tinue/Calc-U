#pragma once
#include "applog/AppLog.hpp"
#include "machine/Ids.hpp"
#include "opening/ProgramLoader.hpp"
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

// An assembly source opened to be loaded: assembled by the product's
// assembler (ProgramLoader::assemble) into the loadable file its `.machine`
// names (libsharpdx: a `.ce140f.bin`, `.ce158.bin` or `.pc1600.bin`, each
// with its header), which then loads as that file would. The files it
// includes are read beside it, through the host's files; a source without a
// path (a Web upload) has only itself.

namespace calcu::opening {

// A name that ends in `.asm` and is longer than it (in ASCII lower case).
bool isAssemblySourceName(std::string_view lowerName);
// A source to assemble: a file whose name (or path) is an assembly
// source's, the loader reading it as no program (content over the name).
bool isAssemblySource(const ProgramLoader&, const ProgramBytes&, std::string_view name);

// The source's absolute path with `/` between its parts, as cuasm takes it:
// `path` made absolute, or without one "/<name>".
std::string sourcePathOf(std::string_view name, const std::optional<std::string>& path);

struct AssembledProgram {
    std::string name;   // the loadable file's name ("store.ce140f.bin")
    std::string path;   // where cuasm would write it, beside the source; empty without the source's path
    ProgramBytes bytes;
    std::vector<std::string> usage;   // the source's `.usage` lines
    std::vector<std::string> machines;   // the source's `.machine` names (machine::wrongMachine)
    std::vector<std::string> unusedDefines;   // names of `defines` the source has no `NAME ?= …` for
};

// The loadable file of the source `name` (at `path` where the host has it),
// or the refusal, which names the file: cuasm's diagnostics as it prints
// them when it does not assemble. Its warnings go into the app log. A
// source for other machines than `running` is refused; nullptr: not asked.
std::variant<AssembledProgram, std::string> assembleForLoading(const ProgramLoader&, std::string_view name,
                                                               const std::optional<std::string>& path,
                                                               const ProgramBytes& source,
                                                               const machine::MachineDescriptor* running, applog::AppLog&);

// The same for a source whose files are read by `read` (a preset's
// source): `sourcePath` the absolute path cuasm sees it at, `read` given
// the absolute path of every other file it names, `settings` its -D,
// machine and modules.
std::variant<AssembledProgram, std::string> assembleForLoading(const ProgramLoader&, std::string_view name,
                                                               const std::string& sourcePath, const ProgramBytes& source,
                                                               const SourceRead& read,
                                                               const AssemblySettings&, applog::AppLog&);

} // namespace calcu::opening
