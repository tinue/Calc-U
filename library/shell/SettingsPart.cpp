#include "shell/SettingsPart.hpp"
#include "settings/OpenFolders.hpp"
#include "settings/Startup.hpp"
#include "shell/Inputs.hpp"
#include "files/Files.hpp"
#include "sessions/Args.hpp"
#include <cmath>
#include <filesystem>
#include <utility>

namespace calcu::shell {

namespace {

using sessions::Value;
using settings::KeyDecl;
using settings::ValueKind;

const char* kindName(const KeyDecl& d) {
    if (d.section == "folders") return "folder";
    switch (d.kind) {
    case ValueKind::Text: return "text";
    case ValueKind::Path: return "path";
    case ValueKind::Boolean: return "boolean";
    case ValueKind::Integer: return "integer";
    case ValueKind::Choice: return "choice";
    case ValueKind::ModelOrLast: return "model-or-last";
    case ValueKind::ModelName: return "model-name";
    }
    return "text";
}

// A value as the file writes it: a page's numbers and flags as text.
std::optional<std::string> valueText(const Value& v) {
    if (const auto* s = v.string()) return *s;
    if (const auto* i = v.integer()) return std::to_string(*i);
    if (const auto* b = v.boolean()) return std::string(*b ? "true" : "false");
    if (const auto* r = v.real(); r && std::floor(*r) == *r) return std::to_string(static_cast<long long>(*r));
    return std::nullopt;
}

} // namespace

void tellNotSaved(sessions::SessionContext& c, std::string_view what, const settings::SettingsFile::WriteResult& w) {
    c.notice("The setting holds until you quit; it was not saved: " + w.problem + ".");
    c.appLog().warn(settings::notSavedLine(what, w));
}

SettingsPart::SettingsPart(SettingsPartSetup s) : setup_(std::move(s)) {}

void SettingsPart::attach(sessions::SessionSetup& s) {
    topic_ = &s.stateTopic(kSettingsTopic);
    makeFolders(s.context());
    topic_->set(sessions::valuePayload("settings", state()));
    applyVolume(s.context());
    s.command(commands::kSetSetting, [this](const Value& a, sessions::SessionContext& c) { return set(a, c); });
    s.command(commands::kRememberFolder, [this](const Value& a, sessions::SessionContext& c) -> sessions::CommandOutcome {
        const Value* kind = a.find("kind");
        const Value* folder = a.find("folder");
        if (!kind || !kind->string() || !folder || !folder->string())
            return sessions::Refused{"remember-folder needs kind and folder."};
        const settings::SettingsFile::WriteResult w =
            settings::rememberOpenFolder(*setup_.file, *kind->string(), *folder->string());
        if (!w.ok) c.appLog().warn(settings::notSavedLine("the open folder for " + *kind->string(), w));
        topic_->set(sessions::valuePayload("settings", state()));
        return sessions::Done{};
    });
    s.command(commands::kCheckFolders, [this](const Value&, sessions::SessionContext& c) -> sessions::CommandOutcome {
        makeFolders(c);
        topic_->set(sessions::valuePayload("settings", state()));
        return sessions::Done{};
    });
    s.command(commands::kRememberWindow, [this](const Value& a, sessions::SessionContext& c) -> sessions::CommandOutcome {
        const Value* values = a.find("values");
        const Value::Object* o = values ? values->members() : nullptr;
        if (!o) return sessions::Refused{"remember-window needs values."};
        auto& f = *setup_.file;
        for (const auto& [key, v] : *o) {
            const KeyDecl* d = f.product().find("window", key);
            const auto text = valueText(v);
            if (!d || !text || !settings::accepts(f.product(), *d, *text))
                return sessions::Refused{"There is no window value [window] " + key + " of that kind."};
        }
        for (const auto& [key, v] : *o) {
            const settings::SettingsFile::WriteResult w = f.set("window", key, *valueText(v));
            if (!w.ok) c.appLog().warn(settings::notSavedLine("[window] " + key, w));
        }
        topic_->set(sessions::valuePayload("settings", state()));
        return sessions::Done{};
    });
}

void SettingsPart::applyVolume(sessions::SessionContext& c) const {
    if (setup_.file->product().find("sound", "volume"))
        c.setSoundVolume(static_cast<int>(setup_.file->integer("sound", "volume")));
}

void SettingsPart::beforeFlush(sessions::SessionContext&) {
    if (topic_) topic_->set(sessions::valuePayload("settings", state()));
}

void SettingsPart::operationEnded(sessions::SessionContext&) { presetsMissing_.clear(); }

void SettingsPart::makeFolders(sessions::SessionContext& c) {
    const auto& folders = setup_.file->product().folders;
    if (!setup_.paths || folders.empty() || setup_.paths->hostDirs().frontend != settings::FrontendKind::Qt6) return;
    const std::string before = std::exchange(folderProblem_, {});
    settings::Paths::Ensured e = setup_.paths->ensure(settings::Folder::Save);
    for (const auto& f : folders)
        if (e.ok) e = setup_.paths->ensure(f.which);
    if (e.ok) return;
    folderProblem_ = e.problem;
    if (folderProblem_ != before) c.appLog().warn("Settings: [storage] save-folder: " + folderProblem_);
}

// A bundled one is not looked up: the preset list tells it.
bool SettingsPart::presetMissing(const std::string& ref) const {
    if (ref.empty() || ref.rfind("examples:", 0) == 0) return false;
    const auto known = presetsMissing_.find(ref);
    if (known != presetsMissing_.end()) return known->second;
    const std::string home = setup_.paths ? setup_.paths->hostDirs().home : std::string();
    const std::string path = ref.rfind("~/", 0) == 0 ? home + ref.substr(1) : ref;
    std::error_code ec;
    const bool there = std::filesystem::is_regular_file(files::toPath(path), ec);
    return presetsMissing_[ref] = !there;
}

bool SettingsPart::shown(const KeyDecl& d) const {   // every declared key but [window] and the app's last model
    for (const auto& k : setup_.alsoShown)
        if (k == d.section + "." + d.key) return true;
    return d.section != "window" && !(d.section == "startup" && d.key == "last-model");
}

std::string SettingsPart::inUse(const KeyDecl& d) const {
    if (setup_.inUse)
        if (auto v = setup_.inUse(d.section, d.key)) return *v;
    const auto& f = *setup_.file;
    const std::string home = setup_.paths ? setup_.paths->hostDirs().home : std::string();
    if (d.section == "folders") return settings::openStartFolder(f, d.key, home);
    if (d.kind == ValueKind::ModelOrLast) return settings::startupModel(f);
    if (setup_.paths) {
        const auto& p = *setup_.paths;
        if (d.section == "storage" && d.key == "save-folder") return p.saveFolder();
        if (d.section == "trace" && d.key == "folder") return p.traceFolder().value_or("");
    }
    const std::string value = f.text(d.section, d.key);
    return value.empty() ? d.emptyMeans : value;
}

Value SettingsPart::state() const {
    Value::Array rows;
    const auto& f = *setup_.file;
    const auto& decl = f.product();
    for (const auto& d : decl.keys) {
        if (!shown(d)) continue;
        const bool folder = d.section == "folders";
        std::string value = folder ? settings::fixedOpenFolder(f, d.key) : f.text(d.section, d.key);
        if (d.kind == ValueKind::ModelOrLast) value = decl.groupKey(value);   // any of its models names a group
        if (!d.emptyMeans.empty() && value == d.emptyMeans) value.clear();
        const std::string def = folder ? std::string() : f.resetValue(d);
        Value::Object row;
        row.push_back({"section", Value(d.section)});
        row.push_back({"key", Value(d.key)});
        row.push_back({"kind", Value(kindName(d))});
        row.push_back({"value", Value(value)});
        row.push_back({"default", Value(def)});
        std::vector<std::string> choices;
        if (d.kind == ValueKind::Choice) choices = d.choices;
        if (d.kind == ValueKind::Boolean) choices = {"true", "false"};
        if (d.kind == ValueKind::ModelOrLast) {
            choices.push_back("last");
            for (const auto& g : decl.modelGroups) choices.push_back(g.front());
            if (decl.modelGroups.empty()) choices.insert(choices.end(), decl.models.begin(), decl.models.end());
        }
        if (d.kind == ValueKind::ModelName) choices = decl.models;
        row.push_back({"choices", sessions::textsValue(choices)});
        if (d.min) row.push_back({"min", Value(static_cast<std::int64_t>(*d.min))});
        if (d.max) row.push_back({"max", Value(static_cast<std::int64_t>(*d.max))});
        row.push_back({"inUse", Value(inUse(d))});
        if (!d.emptyMeans.empty()) row.push_back({"emptyMeans", Value(d.emptyMeans)});
        if (d.section == "preset" && presetMissing(value)) row.push_back({"missing", Value(true)});
        if (d.section == "storage" && d.key == "save-folder" && !folderProblem_.empty()) row.push_back({"problem", Value(folderProblem_)});
        // A key an older file lacks was changed by nobody.
        const bool unchanged = value == def || !f.raw(d.section, d.key);
        row.push_back({"isDefault", Value(folder ? !settings::hasFixedOpenFolder(f, d.key) : unchanged)});
        rows.push_back(Value(std::move(row)));
    }
    // The [window] keys as the file has them, for a page's own windows.
    Value::Object window;
    for (const auto& d : decl.keys)
        if (d.section == "window") window.push_back({d.key, Value(f.text(d.section, d.key))});
    const std::string home = setup_.paths ? setup_.paths->hostDirs().home : std::string();
    return Value::object({{"home", home}, {"notSaved", f.notSaved()}, {"rows", Value(std::move(rows))}, {"window", Value(std::move(window))}});
}

sessions::CommandOutcome SettingsPart::set(const Value& args, sessions::SessionContext& c) {
    const Value* sec = args.find("section");
    const Value* key = args.find("key");
    if (!sec || !sec->string() || !key || !key->string()) return sessions::Refused{"set-setting needs section and key."};
    auto& f = *setup_.file;
    const KeyDecl* d = f.product().find(*sec->string(), *key->string());
    if (!d || !shown(*d)) return sessions::Refused{"There is no setting [" + *sec->string() + "] " + *key->string() + "."};
    const Value* v = args.find("value");
    std::string text;
    if (v && !v->isNull()) {
        auto t = valueText(*v);
        if (!t) return sessions::Refused{"The value for [" + d->section + "] " + d->key + " must be text."};
        text = *t;
    } else if (d->section != "folders") {
        text = f.resetValue(*d);
    }
    settings::SettingsFile::WriteResult w;
    if (d->section == "folders") {
        w = settings::setFixedOpenFolder(f, d->key, text);
    } else {
        if (!settings::accepts(f.product(), *d, text))
            return sessions::Refused{"\"" + text + "\" is not a value for [" + d->section + "] " + d->key + "."};
        w = f.set(d->section, d->key, text);
    }
    if (!w.ok) tellNotSaved(c, "[" + d->section + "] " + d->key, w);
    presetsMissing_.clear();
    if (d->section == "storage" && d->key == "save-folder") makeFolders(c);
    if (d->section == "sound" && d->key == "volume") applyVolume(c);
    if (setup_.changed) setup_.changed(d->section, d->key);
    topic_->set(sessions::valuePayload("settings", state()));
    return sessions::Done{};
}

} // namespace calcu::shell
