#include "settings/Declaration.hpp"
#include <algorithm>
#include <charconv>
#include <system_error>
#include <set>
#include <utility>

namespace calcu::settings {

std::string lowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

std::string presetSuffix(const std::string& model) {
    std::string id = lowerAscii(model);
    std::erase(id, '-');
    return "." + id;
}

std::vector<std::string> presetSuffixes(const std::vector<std::string>& models) {
    std::vector<std::string> out;
    for (const std::string& m : models) out.push_back(presetSuffix(m));
    return out;
}

namespace {

bool isKebabCase(std::string_view name) {
    if (name.empty() || name.front() == '-' || name.back() == '-') return false;
    char prev = 0;
    for (char c : name) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
        if (!ok || (c == '-' && prev == '-')) return false;
        prev = c;
    }
    return true;
}

} // namespace

const KeyDecl* ProductDecl::find(std::string_view section, std::string_view key) const {
    const std::string s = lowerAscii(section), k = lowerAscii(key);
    for (const KeyDecl& d : keys)
        if (lowerAscii(d.section) == s && lowerAscii(d.key) == k) return &d;
    return nullptr;
}

bool ProductDecl::isModel(std::string_view name) const {
    return std::find(models.begin(), models.end(), name) != models.end();
}

const std::vector<std::string>* ProductDecl::groupOf(std::string_view model) const {
    for (const auto& g : modelGroups)
        if (std::find(g.begin(), g.end(), model) != g.end()) return &g;
    return nullptr;
}

std::string ProductDecl::groupKey(std::string_view model) const {
    const std::vector<std::string>* group = groupOf(model);
    return group ? group->front() : std::string(model);
}

std::string groupLabel(const std::vector<std::string>& group) {
    std::string out;
    for (const std::string& m : group) {
        const std::size_t dash = m.find('-');
        out += out.empty() ? m : " / " + (dash == std::string::npos ? m : m.substr(dash + 1));
    }
    return out;
}

namespace {

bool isAbsolutePath(std::string_view v) {
    if (v.empty()) return false;
    if (v[0] == '/' || v[0] == '\\') return true;                          // POSIX, \\server\share
    if (v == "~" || v.rfind("~/", 0) == 0 || v.rfind("~\\", 0) == 0) return true;  // the home folder
    return v.size() >= 3 && ((v[0] >= 'A' && v[0] <= 'Z') || (v[0] >= 'a' && v[0] <= 'z')) && v[1] == ':' &&
           (v[2] == '\\' || v[2] == '/');                                  // C:\ or C:/
}

std::optional<long> parseLong(std::string_view v) {
    long out = 0;
    const char* end = v.data() + v.size();
    auto [p, ec] = std::from_chars(v.data(), end, out);
    if (ec != std::errc() || p != end || v.empty()) return std::nullopt;
    return out;
}

KeyDecl key(std::string section, std::string name, ValueKind kind, std::string def, std::string help) {
    KeyDecl d;
    d.section = std::move(section);
    d.key = std::move(name);
    d.kind = kind;
    d.defaultValue = std::move(def);
    d.help = std::move(help);
    return d;
}

} // namespace

bool accepts(const ProductDecl& product, const KeyDecl& decl, std::string_view value) {
    switch (decl.kind) {
    case ValueKind::Text: return true;
    case ValueKind::Path: return value.empty() || isAbsolutePath(value);
    case ValueKind::Boolean: return value == "true" || value == "false";
    case ValueKind::Integer: {
        if (value.empty() && decl.defaultValue.empty()) return true;   // a number not set yet ([window] x)
        const auto n = parseLong(value);
        return n && (!decl.min || *n >= *decl.min) && (!decl.max || *n <= *decl.max);
    }
    case ValueKind::Choice:
        return std::find(decl.choices.begin(), decl.choices.end(), value) != decl.choices.end();
    case ValueKind::ModelOrLast: return value == "last" || product.isModel(value);
    case ValueKind::ModelName: return value.empty() || product.isModel(value);
    }
    return false;
}

std::vector<std::string> checkDeclaration(const ProductDecl& product) {
    std::vector<std::string> problems;
    std::set<std::pair<std::string, std::string>> seen;
    for (const KeyDecl& d : product.keys) {
        const std::string where = "[" + d.section + "] " + d.key;
        if (!isKebabCase(d.section)) problems.push_back(where + ": the section is not kebab-case");
        if (d.section == "preset" || d.section == "default-model" || d.section == "rom") {
            if (!product.isModel(d.key))
                problems.push_back(where + ": a [" + d.section + "] key is a model of the product");
        } else if (!isKebabCase(d.key)) {
            problems.push_back(where + ": the key is not kebab-case");
        }
        if (!seen.insert({lowerAscii(d.section), lowerAscii(d.key)}).second)
            problems.push_back(where + ": declared twice");
        if (!d.defaultValue.empty() && !accepts(product, d, d.defaultValue))
            problems.push_back(where + ": the key does not accept its default");
        if (!d.firstValue.empty() && !accepts(product, d, d.firstValue))
            problems.push_back(where + ": the key does not accept its first value");
        if (!d.choiceLabels.empty() && d.choiceLabels.size() != d.choices.size())
            problems.push_back(where + ": not one label per choice");
    }
    return problems;
}

namespace family {

KeyDecl startupModel() {
    KeyDecl d = key("startup", "model", ValueKind::ModelOrLast, "last",
                    "The model at start: last (the model used last) or a model's name.");
    d.label = "Startup model";
    return d;
}
KeyDecl startupLastModel() {
    KeyDecl d = key("startup", "last-model", ValueKind::ModelName, "", "The model used last (written by the app).");
    d.writtenByApp = true;
    return d;
}
KeyDecl presetFor(const std::string& model, const std::string& firstPreset) {
    KeyDecl d = key("preset", model, ValueKind::Text, "", "The startup preset of the " + model + "; empty: none.");
    d.firstValue = firstPreset;
    d.label = model;
    return d;
}
KeyDecl presetFor(const std::vector<std::string>& group, const std::string& firstPreset) {
    KeyDecl d = presetFor(group.front(), firstPreset);
    d.label = groupLabel(group);
    d.help = "The startup preset of the " + d.label + "; empty: none.";
    return d;
}
KeyDecl defaultModel(const std::vector<std::string>& group) {
    KeyDecl d = key("default-model", group.front(), ValueKind::Choice, "",
                    "The default model of " + groupLabel(group) + "; empty: the most powerful one, the " + group.back() + ".");
    d.choices = group;
    d.choices.insert(d.choices.begin(), "");
    d.emptyMeans = group.back();
    return d;
}
KeyDecl rom(const std::string& model, const std::vector<std::string>& variants, const std::string& defaultVariant) {
    std::string names;
    for (const std::string& v : variants) names += v + ", ";
    KeyDecl d = key("rom", model, ValueKind::Choice, "",
                    "The ROM the " + model + " starts with: " + names + "or empty: " + defaultVariant + ".");
    d.choices = variants;
    d.choices.insert(d.choices.begin(), "");
    d.emptyMeans = defaultVariant;
    return d;
}
KeyDecl saveFolder() {
    KeyDecl d = key("storage", "save-folder", ValueKind::Path, "",
                    "The save folder; empty: the product's folder in the home folder (Qt6 only).");
    d.label = "Save folder";
    return d;
}
KeyDecl cassetteFolder() {
    KeyDecl d = key("storage", "cassette-folder", ValueKind::Path, "",
                    "The folder for cassettes; empty: Cassettes in the save folder.");
    d.label = "Cassettes";
    return d;
}
KeyDecl traceFolder() {
    KeyDecl d = key("trace", "folder", ValueKind::Path, "", "The folder for traces; empty: the save folder.");
    d.label = "Trace folder";
    return d;
}
KeyDecl traceMaxFileSizeMb() {
    KeyDecl d = key("trace", "max-file-size-mb", ValueKind::Integer, "50", "The largest trace file in MiB; zero or less: 50.");
    d.label = "Maximum file size (MB)";
    return d;
}
KeyDecl traceLocation() {
    KeyDecl d = key("trace", "location", ValueKind::Choice, "app-support",
                    "Where traces go: app-support or icloud (Swift only).");
    d.choices = {"app-support", "icloud"};
    return d;
}
KeyDecl appLogLevel() {
    KeyDecl d = key("app-log", "level", ValueKind::Choice, "default",
                    "How much the app log keeps: default (warn; info in a development build), error, warn, info or debug.");
    d.choices = {"default", "error", "warn", "info", "debug"};
    d.label = "App log level";
    d.choiceLabels = {"Default", "Error", "Warning", "Info", "Debug"};
    return d;
}
KeyDecl soundVolume() {
    KeyDecl d = key("sound", "volume", ValueKind::Integer, "50",
                    "The calculator's sound: 0 (off) to 100 (as loud as the machine makes it); the system volume applies on top.");
    d.min = 0;
    d.max = 100;
    d.label = "Volume";
    d.slider = true;
    return d;
}
KeyDecl serialLinkFolder() {
    return key("serial", "link-folder", ValueKind::Path, "", "The folder for serial links; empty: the save folder.");
}
KeyDecl dapEnabled() {
    return key("debug", "dap-enabled", ValueKind::Boolean, "false",
               "The debug server for VS Code (DAP, on 127.0.0.1 only): true or false.");
}
KeyDecl dapPort(int defaultPort) {
    const std::string port = std::to_string(defaultPort);
    KeyDecl d = key("debug", "dap-port", ValueKind::Integer, port, "The port of the debug server, 1024 to 65535; else " + port + ".");
    d.min = 1024;
    d.max = 65535;
    return d;
}
KeyDecl openFolder(const std::string& kind, std::string label) {
    KeyDecl d = key("folders", kind, ValueKind::Text, "",
                    "Where the dialog for " + kind + " starts: the folder last used, or fixed:<folder>.");
    d.writtenByApp = true;
    if (label.empty()) {   // "<Kind> folder"
        label = kind;
        if (!label.empty() && label[0] >= 'a' && label[0] <= 'z') label[0] = static_cast<char>(label[0] - 'a' + 'A');
        for (auto& ch : label)
            if (ch == '-') ch = ' ';
        label += " folder";
    }
    d.label = std::move(label);
    return d;
}

std::vector<KeyDecl> programFolders() {
    return {openFolder(kProgramsFolder, "Programs folder")};
}

} // namespace family

} // namespace calcu::settings
