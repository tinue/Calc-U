#include "dap/DapConfig.hpp"

#include <memory>
#include <optional>
#include <utility>
#include <variant>

#include "debugger/DebugBlock.hpp"
#include "debugger/Listing.hpp"
#include "formats/Number.hpp"
#include "formats/Yaml.hpp"

namespace calcu::dap {

namespace {

// A `debug:` block value as the configuration's JSON. Bare `true`/`false`
// become booleans; every other scalar stays text, read later by numberOf()
// with the preset's rule.
Value fromYaml(const calcu::formats::YamlNode& n) {
    using Type = calcu::formats::YamlNode::Type;
    switch (n.type) {
    case Type::Map: {
        Value::Object o;
        for (const auto& kv : n.map) o.push_back(Value::Member{kv.first, fromYaml(kv.second)});
        return Value(std::move(o));
    }
    case Type::Sequence: {
        Value::Array a;
        for (const auto& item : n.seq) a.push_back(fromYaml(item));
        return Value(std::move(a));
    }
    case Type::Scalar: {
        std::string text, ignored;
        n.asString(&text, &ignored);
        if (n.scalar != text) return Value(std::move(text));   // quoted
        if (text == "true") return Value(true);
        if (text == "false") return Value(false);
        return Value(std::move(text));
    }
    case Type::Null: break;
    }
    return Value();
}

} // namespace

bool effectiveConfig(const Value& args, const calcu::presets::ReadSetup& read, const calcu::presets::PresetBundle* bundle,
                     Value* out, std::string* error) {
    const std::string project = textOf(args, "project");
    if (project.empty()) {
        *out = args;
        return true;
    }
    // The block as the library's reader keeps it.
    const std::string path = calcu::debugger::absolutePath(project);
    const auto block = calcu::debugger::debugBlockOf(path, read, bundle);
    if (const auto* why = std::get_if<std::string>(&block)) {
        *error = "Project " + project + ": " + *why;
        return false;
    }
    const auto& debugBlock = std::get<std::shared_ptr<const calcu::debugger::DebugBlock>>(block);
    Value::Object merged;
    if (debugBlock && debugBlock->node.isMap()) merged = membersOf(fromYaml(debugBlock->node));
    put(merged, "preset", Value(path));
    for (const Value::Member& m : membersOf(args)) {
        const Value* base = nullptr;
        for (const Value::Member& b : merged)
            if (b.key == m.key) base = &b.value;
        if (m.key == "romSources" && base) {
            // A folder or a list of them, on both sides.
            Value::Array both;
            for (const Value* v : {base, &m.value}) {
                if (v->string()) both.push_back(*v);
                else if (v->elements()) both.insert(both.end(), v->elements()->begin(), v->elements()->end());
            }
            put(merged, m.key, Value(std::move(both)));
        } else if ((m.key == "listings" || m.key == "symbols") && isArray(base) && isArray(&m.value)) {
            Value::Array both = *base->elements();
            for (const Value& v : *m.value.elements()) both.push_back(v);
            put(merged, m.key, Value(std::move(both)));
        } else if (m.key == "program" && isObject(base)) {
            Value::Object program = membersOf(*base);
            for (const Value::Member& p : membersOf(m.value)) put(program, p.key, p.value);
            put(merged, m.key, Value(std::move(program)));
        } else {
            put(merged, m.key, m.value);
        }
    }
    *out = Value(std::move(merged));
    return true;
}

bool numberOf(const Value& v, std::uint32_t max, std::uint32_t* out) {
    std::int64_t n = 0;
    if (const std::int64_t* i = v.integer()) {
        n = *i;
    } else if (const double* d = v.real()) {
        if (*d < 0 || *d != static_cast<double>(static_cast<std::int64_t>(*d))) return false;
        n = static_cast<std::int64_t>(*d);
    } else if (const std::string* s = v.string()) {
        const auto parsed = calcu::formats::parseNumber(*s);
        if (!parsed) return false;
        n = *parsed;
    } else {
        return false;
    }
    if (n < 0 || n > static_cast<std::int64_t>(max)) return false;
    *out = static_cast<std::uint32_t>(n);
    return true;
}

namespace {

// The text of a Choice value: text as it is, a whole number as its
// decimal text (`"bank": 3` for the choice "3"); none for anything else.
std::optional<std::string> choiceText(const Value& v) {
    if (const std::string* s = v.string()) return *s;
    if (const std::int64_t* i = v.integer()) return std::to_string(*i);
    if (const double* d = v.real(); d && *d >= 0 && *d == static_cast<double>(static_cast<std::int64_t>(*d)))
        return std::to_string(static_cast<std::int64_t>(*d));
    return std::nullopt;
}

} // namespace

calcu::debugger::Qualifier qualifierOf(const Value& o, const calcu::debugger::attach::Table& table) {
    using calcu::debugger::attach::Kind;
    calcu::debugger::Qualifier q;
    for (const calcu::debugger::attach::Key& key : table) {
        if (!key.qualifier) continue;
        const Value* v = o.find(key.name);
        if (!v) continue;
        if (key.kind == Kind::Choice) {
            std::string why;
            if (const auto text = choiceText(*v); text && calcu::debugger::attach::checkScalar(key, *text, &why))
                q.fields.push_back(calcu::debugger::attach::qualifierField(key, *text));
            continue;
        }
        std::uint32_t n = 0;
        if (numberOf(*v, key.max, &n) && n >= key.min) q.fields.push_back(calcu::debugger::attach::qualifierField(key, n));
    }
    return q;
}

bool checkAttach(const Value& o, const calcu::debugger::attach::Table& table, const calcu::debugger::attach::Tables& keys,
                 std::string* error) {
    using namespace calcu::debugger::attach;
    for (const Key& key : table) {
        const Value* v = o.find(key.name);
        if (!v || v->isNull()) continue;
        const auto bad = [&](const std::string& what) {
            *error = std::string("Bad \"") + key.name + "\": " + what;
            return false;
        };
        std::string why;
        switch (key.kind) {
        case Kind::Map:
            if (!v->members()) return bad("a block of settings");
            if (!checkAttach(*v, keys.program, keys, error)) return false;
            break;
        case Kind::FileList:
            if (!v->elements()) return bad("a list of paths or {path, ...} objects");
            for (const Value& item : *v->elements()) {
                if (item.string()) continue;
                if (!item.members()) return bad("a list of paths or {path, ...} objects");
                if (!checkAttach(item, itemKeys(keys, key), keys, error)) return false;
            }
            break;
        case Kind::PathList:
            if (!v->elements()) return bad("a list of paths");
            for (const Value& item : *v->elements())
                if (!item.string()) return bad("a list of paths");
            break;
        case Kind::Folders:
            if (v->string()) break;
            if (!v->elements()) return bad("a folder or a list of folders");
            for (const Value& item : *v->elements())
                if (!item.string()) return bad("a folder or a list of folders");
            break;
        case Kind::Bool:
            if (!v->boolean()) return bad("true or false");
            break;
        case Kind::Number: {
            std::uint32_t n = 0;
            if (!numberOf(*v, key.max, &n) || n < key.min) return bad(describe(key));
            break;
        }
        case Kind::Choice: {
            // A qualifier's choices may be numbers ("bank": 3).
            const std::optional<std::string> text = key.qualifier ? choiceText(*v)
                                                    : v->string() ? std::optional<std::string>(*v->string())
                                                                  : std::nullopt;
            if (!text) return bad("text");
            if (!checkScalar(key, *text, &why)) return bad(why);
            break;
        }
        case Kind::Text:   // `entry` may be a number
            if (!v->string() && !v->integer() && !v->real()) return bad("text");
            break;
        case Kind::Path:
            if (!v->string()) return bad("a path");
            break;
        }
    }
    return true;
}

} // namespace calcu::dap
