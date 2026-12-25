#include "opening/AssemblySource.hpp"

#include "files/Files.hpp"
#include "machine/ProgramMachines.hpp"
#include "opening/Classify.hpp"
#include "sessions/Json.hpp"
#include <filesystem>
#include <system_error>
#include <vector>

namespace calcu::opening {

std::string sourcePathOf(std::string_view name, const std::optional<std::string>& path) {
    if (!path || path->empty()) return "/" + files::plainFileName(name);
    std::error_code ec;
    std::filesystem::path p = std::filesystem::absolute(files::toPath(*path), ec);
    if (ec) p = files::toPath(*path);
    return files::fromPath(p.lexically_normal());
}

namespace {

// The file each output loads as: its loadable file, else its plain one, by
// the debug info's `outputs` (`loadable.file`, `file`: relative to the
// debug info's folder). The plain files come along with the debug info
// (which names them), so the names cannot tell. Without debug info, every
// file.
std::vector<const AssembledFile*> loadableFiles(const std::vector<AssembledFile>& files) {
    const AssembledFile* debug = nullptr;
    for (const AssembledFile& f : files)
        if (endsWith(lowerAscii(f.path), ".dbg.json")) debug = &f;
    std::vector<const AssembledFile*> out;
    if (!debug) {
        for (const AssembledFile& f : files) out.push_back(&f);
        return out;
    }
    const std::string dir = debug->path.substr(0, debug->path.rfind('/') + 1);
    const auto info = sessions::parseJson(std::string_view(reinterpret_cast<const char*>(debug->bytes.data()),
                                                           debug->bytes.size()));
    const sessions::Value* outputs = info ? sessions::member(*info, "outputs") : nullptr;
    if (!sessions::isArray(outputs)) return out;
    for (const sessions::Value& o : *outputs->elements()) {
        const sessions::Value* loadable = sessions::member(o, "loadable");
        const std::string file = sessions::isObject(loadable) ? sessions::textOf(*loadable, "file")
                                                              : sessions::textOf(o, "file");
        const std::string path = files::fromPath(files::toPath(dir + file).lexically_normal());
        for (const AssembledFile& f : files)
            if (f.path == path) out.push_back(&f);
    }
    return out;
}

std::string trimmed(std::string s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}

// A source that does not assemble, in a few words: its first error as cuasm
// prints it (no source line, no caret) and how many more there are; all of
// them go to the app log. A source of another assembler gives hundreds.
std::string notAssembled(const std::string& shown, const Assembly& a, applog::AppLog& log) {
    log.warn(shown + " does not assemble:\n" + trimmed(a.rendered));
    std::string first;
    std::size_t errors = 0;
    for (std::size_t at = 0; at < a.rendered.size();) {
        std::size_t end = a.rendered.find('\n', at);
        if (end == std::string::npos) end = a.rendered.size();
        const std::string line = a.rendered.substr(at, end - at);
        if (line.find(": error: ") != std::string::npos && line.rfind(' ', 0) != 0) {
            if (first.empty()) first = line;
            ++errors;
        }
        at = end + 1;
    }
    if (first.empty()) return shown + " does not assemble:\n" + trimmed(a.rendered);   // only a run-wide message
    std::string out = shown + " does not assemble: " + first;
    if (errors > 1)
        out += "\n(and " + std::to_string(errors - 1) + " more error" + (errors == 2 ? "" : "s") +
               "; all of them are in the app log)";
    return out;
}

std::variant<AssembledProgram, std::string> assembled(const ProgramLoader& loader, std::string_view name,
                                                      const std::string& sourcePath, bool hasFolder,
                                                      const SourceRead& read, const AssemblySettings& settings,
                                                      applog::AppLog& log) {
    const std::string shown(name);
    const std::optional<Assembly> a = loader.assemble(sourcePath, "load", /*debug=*/true, read, settings);
    if (!a) return shown + " is an assembly source, which this product cannot assemble.";
    if (!a->ok) return notAssembled(shown, *a, log);
    if (!trimmed(a->rendered).empty()) log.info(shown + ": cuasm warns:\n" + trimmed(a->rendered));
    const std::vector<const AssembledFile*> loadable = loadableFiles(a->files);
    if (loadable.empty()) return shown + " assembles into no loadable file.";
    if (loadable.size() > 1) {
        std::string names;
        for (const AssembledFile* f : loadable) names += (names.empty() ? "" : ", ") + files::plainFileName(f->path);
        return shown + " assembles into " + std::to_string(loadable.size()) + " loadable files (" + names +
               "); assemble it with cuasm and load each of them.";
    }
    AssembledProgram p;
    p.name = files::plainFileName(loadable.front()->path);
    if (hasFolder) p.path = loadable.front()->path;
    p.bytes = loadable.front()->bytes;
    p.usage = a->usage;
    p.machines = a->machines;
    // cuasm only warns about a -D no `NAME ?=` takes: "-D NAME: …", about the whole run.
    for (const AssemblyDiagnostic& d : a->diagnostics) {
        const std::size_t colon = d.message.find(':');
        if (d.severity == "warning" && d.file.empty() && d.message.rfind("-D ", 0) == 0 && colon != std::string::npos)
            p.unusedDefines.push_back(d.message.substr(3, colon - 3));
    }
    return p;
}

} // namespace

bool isAssemblySourceName(std::string_view lowerName) {
    return lowerName.size() > 4 && endsWith(lowerName, ".asm");
}

bool isAssemblySource(const ProgramLoader& loader, const ProgramBytes& bytes, std::string_view name) {
    return isAssemblySourceName(lowerAscii(files::plainFileName(name))) &&
           loader.kindOf(bytes, name) == ProgramKind::None;
}

std::variant<AssembledProgram, std::string> assembleForLoading(const ProgramLoader& loader, std::string_view name,
                                                               const std::optional<std::string>& path,
                                                               const ProgramBytes& source,
                                                               const machine::MachineDescriptor* running, applog::AppLog& log) {
    const std::string sourcePath = sourcePathOf(name, path);
    const bool hasFolder = path && !path->empty();
    bool missed = false;   // a file it names was not found
    const SourceRead read = [&](const std::string& p) -> std::optional<ProgramBytes> {
        if (p == sourcePath) return source;
        std::optional<ProgramBytes> bytes;
        std::error_code ec;
        if (hasFolder && std::filesystem::is_regular_file(files::toPath(p), ec)) bytes = files::readBytes(files::toPath(p));
        if (!bytes) missed = true;
        return bytes;
    };
    auto result = assembled(loader, name, sourcePath, hasFolder, read, {}, log);
    if (auto* why = std::get_if<std::string>(&result); why && !hasFolder && missed)
        *why += "\n" + std::string(name) + " was opened without its folder, so the files it includes cannot be read; "
                                            "put them into the source.";
    if (const auto* p = std::get_if<AssembledProgram>(&result); p && running)
        if (std::string why = machine::wrongMachine(name, p->machines, *running); !why.empty()) return why;
    return result;
}

std::variant<AssembledProgram, std::string> assembleForLoading(const ProgramLoader& loader, std::string_view name,
                                                               const std::string& sourcePath, const ProgramBytes& source,
                                                               const SourceRead& read,
                                                               const AssemblySettings& settings, applog::AppLog& log) {
    const SourceRead all = [&](const std::string& p) -> std::optional<ProgramBytes> {
        if (p == sourcePath) return source;
        return read(p);
    };
    return assembled(loader, name, sourcePath, true, all, settings, log);
}

} // namespace calcu::opening
