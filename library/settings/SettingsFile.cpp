#include "settings/SettingsFile.hpp"
#include "settings/AtomicFile.hpp"
#include "settings/OpenFolders.hpp"
#include "settings/Startup.hpp"
#include <algorithm>
#include <charconv>
#include <system_error>

namespace calcu::settings {

namespace {

IniDocument defaultDocument(const ProductDecl& product) {
    ParseResult r = IniDocument::parse(SettingsFile::defaultText(product));
    return r.doc ? std::move(*r.doc) : IniDocument{};
}

// Read when the parsed file has the current version, else why not.
Outcome versionOutcome(const IniDocument& doc) {
    const auto v = doc.get("", kFormatVersionKey);
    if (!v) return Outcome::NoVersion;
    if (*v != std::to_string(kFormatVersion)) return Outcome::OtherVersion;
    return Outcome::Read;
}

std::optional<long> toLong(std::string_view v) {
    long out = 0;
    const char* end = v.data() + v.size();
    auto [p, ec] = std::from_chars(v.data(), end, out);
    if (v.empty() || ec != std::errc() || p != end) return std::nullopt;
    return out;
}

} // namespace

std::string SettingsFile::defaultText(const ProductDecl& product) {
    std::string out = std::string(kFormatVersionKey) + " = " + std::to_string(kFormatVersion) + "\n";
    std::vector<std::string> sections;
    for (const KeyDecl& k : product.keys)
        if (std::find(sections.begin(), sections.end(), k.section) == sections.end()) sections.push_back(k.section);
    for (const std::string& s : sections) {
        out += "\n[" + s + "]\n";
        for (const KeyDecl& k : product.keys) {
            if (k.section != s) continue;
            if (!k.help.empty()) out += "# " + k.help + "\n";
            out += k.defaultValue.empty() ? k.key + " =\n" : k.key + " = " + k.defaultValue + "\n";
        }
    }
    return out;
}

SettingsFile SettingsFile::defaultsOnly(const ProductDecl& product) {
    SettingsFile f;
    f.product_ = &product;
    f.outcome_ = Outcome::DefaultsOnly;
    f.doc_ = defaultDocument(product);
    return f;
}

SettingsFile SettingsFile::open(const ProductDecl& product, std::string path, bool firstValues) {
    SettingsFile f;
    f.product_ = &product;
    f.path_ = std::move(path);
    f.firstValues_ = firstValues;
    f.doc_ = defaultDocument(product);
    std::string why;
    const std::optional<std::string> bytes = readWholeFile(f.path_, &why);
    if (!bytes) {
        if (fileExists(f.path_)) {
            f.outcome_ = Outcome::Unreadable;
            f.problem_ = f.path_ + " cannot be read (" + why + "); the settings have their defaults and are not saved in this run";
            return f;
        }
        // The first start: written at once, with every key at its default
        // or its first value.
        f.outcome_ = Outcome::Created;
        f.writable_ = true;
        if (firstValues)
            for (const KeyDecl& k : product.keys)
                if (!k.firstValue.empty()) f.doc_.set(k.section, k.key, k.firstValue);
        const FileWrite w = writeFileAtomically(f.path_, f.doc_.text());
        if (!w.ok) f.problem_ = w.problem;
        return f;
    }
    ParseResult parsed = IniDocument::parse(*bytes);
    if (!parsed.doc) {
        f.outcome_ = Outcome::Unreadable;
        f.problem_ = f.path_ + " is not a settings file (" + parsed.problem +
                     "); it is left as it is, the settings have their defaults and are not saved in this run";
        return f;
    }
    f.outcome_ = versionOutcome(*parsed.doc);
    if (f.outcome_ == Outcome::NoVersion) {
        f.problem_ = f.path_ + " has no " + kFormatVersionKey +
                     "; it is not read, the settings have their defaults and are not saved in this run";
        return f;
    }
    if (f.outcome_ == Outcome::OtherVersion) {
        f.problem_ = f.path_ + " has " + kFormatVersionKey + " " + parsed.doc->get("", kFormatVersionKey).value_or("") +
                     ", this release reads " + std::to_string(kFormatVersion) +
                     "; it is not read, the settings have their defaults and are not saved in this run";
        return f;
    }
    f.doc_ = std::move(*parsed.doc);
    f.writable_ = true;
    f.migrateProgramFolders();
    f.migrateSplitFolders();
    f.migrateModelGroups();
    return f;
}

// [folders] basic-programs and machine-code became one [folders] programs.
// A file without it takes one of the two (a fixed folder before a folder
// last used; of two of the same sort the BASIC one, as nothing tells which
// was used last), and loses the two lines. The keys are no longer declared,
// so they are read raw.
void SettingsFile::migrateProgramFolders() {
    constexpr const char* kSection = "folders";
    const char* const kOld[] = {"basic-programs", "machine-code"};   // in the order that wins
    if (!product_->find(kSection, family::kProgramsFolder) || doc_.get(kSection, family::kProgramsFolder)) return;
    std::optional<std::string> fixed, last;
    bool found = false;
    for (const char* key : kOld) {
        const std::optional<std::string> v = doc_.get(kSection, key);
        if (!v) continue;
        found = true;
        if (v->empty()) continue;
        std::optional<std::string>& sort = v->rfind(kFixedPrefix, 0) == 0 ? fixed : last;
        if (!sort) sort = *v;
    }
    if (!found) return;
    doc_.set(kSection, family::kProgramsFolder, fixed ? *fixed : last.value_or(""));
    pending_.push_back({kSection, family::kProgramsFolder});
    for (const char* key : kOld) {
        doc_.remove(kSection, key);
        pending_.push_back({kSection, key});
    }
    writePending();   // a file that cannot be written now is migrated again at the next start
}

// One key of [folders] became several (ProductDecl::splitFolders): each that
// the file lacks takes its value, so every dialog starts where it did.
void SettingsFile::migrateSplitFolders() {
    constexpr const char* kSection = "folders";
    bool found = false;
    for (const auto& [old, now] : product_->splitFolders) {
        const std::optional<std::string> v = doc_.get(kSection, old);
        if (!v) continue;
        found = true;
        for (const std::string& key : now) {
            if (doc_.get(kSection, key)) continue;
            doc_.set(kSection, key, *v);
            pending_.push_back({kSection, key});
        }
        doc_.remove(kSection, old);
        pending_.push_back({kSection, old});
    }
    if (found) writePending();   // a file that cannot be written now is migrated again at the next start
}

// A file from before the groups has one [preset] key per model and no
// [default-model]. The startup model it names becomes its group's default, so
// the same machine starts; of a group's presets the default model's is taken,
// as the other model's would be refused at every start.
void SettingsFile::migrateModelGroups() {
    auto put = [this](const char* section, const std::string& key, const std::string& value) {
        doc_.set(section, key, value);
        pending_.push_back({section, lowerAscii(key)});
    };
    auto present = [this](std::string value) {
        for (const auto& [old, now] : product_->renamedPresets)
            if (value == old) return now;
        return value;
    };
    for (const std::vector<std::string>& group : product_->modelGroups) {
        const std::string& key = group.front();
        if (group.size() > 1 && !doc_.get("default-model", key)) {   // written also when empty: done once
            const std::string startup = text("startup", "model");
            const bool names = product_->groupOf(startup) == &group;
            put("default-model", key, names && startup != product_->defaultOf(group) ? startup : std::string());
            if (names && startup != key) put("startup", "model", key);
        }
        const std::string byDefault = defaultModel(*this, key);
        std::optional<std::string> taken;
        std::vector<std::pair<std::string, std::string>> others;
        for (const std::string& m : group)
            if (const auto v = doc_.get("preset", m)) {
                if (m == byDefault) taken = present(*v);
                else others.push_back({m, present(*v)});
            }
        if (!taken && others.empty()) continue;
        if (!taken) taken = others.front().second;
        for (const auto& [m, preset] : others)
            if (!preset.empty() && preset != *taken)
                takenOver_.push_back("[preset] " + m + " = " + preset + " is gone: the " + groupLabel(group) +
                                     " have one startup preset, the one of the " + byDefault);
        for (const std::string& m : group)
            if (m != key && doc_.get("preset", m)) {
                doc_.remove("preset", m);
                pending_.push_back({"preset", lowerAscii(m)});
            }
        if (doc_.get("preset", key) != taken) put("preset", key, *taken);
    }
    if (!pending_.empty()) writePending();   // a file that cannot be written now is migrated again at the next start
}

std::optional<std::string> SettingsFile::raw(std::string_view section, std::string_view key) const {
    return doc_.get(section, key);
}

std::string SettingsFile::resetValue(const KeyDecl& d) const {
    return firstValues_ && !d.firstValue.empty() ? d.firstValue : d.defaultValue;
}

std::string SettingsFile::notSaved() const {
    if (outcome_ == Outcome::DefaultsOnly) return {};
    return writable_ ? writeProblem_ : problem_;
}

std::vector<std::string> SettingsFile::notAccepted() const {
    std::vector<std::string> out;
    for (const KeyDecl& k : product_->keys) {
        const std::optional<std::string> value = doc_.get(k.section, k.key);
        if (value && !accepts(*product_, k, *value))
            out.push_back("[" + k.section + "] " + k.key + " = \"" + *value + "\"");
    }
    return out;
}

std::string SettingsFile::text(std::string_view section, std::string_view key) const {
    const std::optional<std::string> value = doc_.get(section, key);
    const KeyDecl* decl = product_->find(section, key);
    if (!decl) return value.value_or("");
    if (value && accepts(*product_, *decl, *value)) return *value;
    return decl->defaultValue;
}

bool SettingsFile::boolean(std::string_view section, std::string_view key) const {
    return text(section, key) == "true";
}

long SettingsFile::integer(std::string_view section, std::string_view key) const {
    if (const auto n = toLong(text(section, key))) return *n;
    return 0;
}

SettingsFile::WriteResult SettingsFile::set(std::string_view section, std::string_view key, std::string_view value) {
    if (doc_.get(section, key) == std::optional<std::string>(std::string(value))) return {};
    doc_.set(section, key, value);
    if (outcome_ == Outcome::DefaultsOnly) return {};
    if (!writable_) return {false, problem_};
    const std::pair<std::string, std::string> id{lowerAscii(section), lowerAscii(key)};
    if (std::find(pending_.begin(), pending_.end(), id) == pending_.end()) pending_.push_back(id);
    return writePending();
}

SettingsFile::WriteResult SettingsFile::writePending() {
    WriteResult r = mergeAndWrite();
    writeProblem_ = r.problem;
    return r;
}

// Merge on write: the file on disk takes this run's pending changes and keeps
// everything else, also another instance's keys.
SettingsFile::WriteResult SettingsFile::mergeAndWrite() {
    IniDocument disk = doc_;  // the file is gone: write it whole
    if (const std::optional<std::string> bytes = readWholeFile(path_)) {
        ParseResult parsed = IniDocument::parse(*bytes);
        if (!parsed.doc)
            return {false, path_ + " was changed while the product runs and cannot be read now (" +
                               parsed.problem + ")"};
        if (versionOutcome(*parsed.doc) != Outcome::Read)
            return {false, path_ + " was changed while the product runs and cannot be read now"};
        disk = std::move(*parsed.doc);
        for (const auto& [s, k] : pending_) {
            if (const auto v = doc_.get(s, k)) disk.set(s, k, *v);
            else disk.remove(s, k);   // removed in this run
        }
    }
    const FileWrite w = writeFileAtomically(path_, disk.text());
    if (!w.ok) return {false, w.problem};
    pending_.clear();
    return {};
}

std::string notSavedLine(std::string_view what, const SettingsFile::WriteResult& w) {
    return "Settings: " + std::string(what) + " not saved: " + w.problem;
}

} // namespace calcu::settings
