#pragma once
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "debugger/Qualifier.hpp"
#include "formats/Number.hpp"
#include "machine/Ids.hpp"

// ── The debugger's attach keys ───────────────────────────────────────────
//
// The keys a launch configuration and a project preset's `debug:` block
// share, as a product's tables (Tables): the preset reader
// (DebugBlock.hpp) takes exactly these keys, checks their values and
// resolves the paths; the debug adapter (dap/DapConfig.hpp) checks the
// same values in a launch configuration, which also carries the IDE's own
// keys. `project` and `preset` are launch-configuration keys only.
namespace calcu::debugger::attach {

enum class Kind {
    Text,     ///< any text
    Path,     ///< a file, relative to the preset
    PathList, ///< a list of files
    Folders,  ///< a folder, or a list of folders
    Bool,     ///< true / false
    Number,   ///< the preset number rule, min..max
    Choice,   ///< one of `choices`
    Map,      ///< `program`: the program keys
    FileList, ///< `listings` / `symbols`: items are a path or a map of the listing / symbol keys
};

struct Key {
    const char* name;
    Kind kind;
    uint32_t max = 0;                   ///< Number
    std::vector<const char*> choices{}; ///< Choice
    /// A Number or Choice that is a qualifier field of the debug targets:
    /// the text a message puts before its value ("bank ", "pv="); null:
    /// none. A Choice qualifier takes its values as the target writes
    /// them ("3a"); a number given for it is its decimal text.
    const char* qualifier = nullptr;
    uint32_t min = 0;   ///< Number
    /// A qualifier whose target writes its values in hex ("0x0a"): its
    /// value and message take that form, so they match the target's.
    bool hex = false;
};

using Table = std::vector<Key>;

/// A product's keys: the top level, `program:`, and the map items of
/// `listings:` and `symbols:`.
struct Tables {
    Table block, program, listing, symbol;
};

/// The keys of a model: a product's machines may differ in their qualifier
/// fields. The tables outlive the function's callers.
using TablesOf = std::function<const Tables&(const calcu::machine::ModelId&)>;

/// The same `tables` (which outlive the function) for every model.
inline TablesOf forEveryModel(const Tables& tables) {
    return [&tables](const calcu::machine::ModelId&) -> const Tables& { return tables; };
}

// The keys every product has; a product adds its own (a model, its
// qualifier fields) and names its CPUs.

/// The top level.
inline Table commonBlockKeys() {
    return {
        {"reset", Kind::Choice, 0, {"none", "reset", "allReset"}},
        {"stopOnEntry", Kind::Bool},
        {"command", Kind::Text},
        {"program", Kind::Map},
        {"listings", Kind::FileList},
        {"symbols", Kind::FileList},
        {"boot", Kind::Choice, 0, {"debug"}},
        {"romSources", Kind::Folders},
    };
}

/// `program:` -- the program to load.
inline Table commonProgramKeys(const std::vector<const char*>& cpus) {
    return {
        {"bin", Kind::Path},
        {"listing", Kind::Path},
        {"symbols", Kind::PathList},
        {"cpu", Kind::Choice, 0, cpus},
        {"address", Kind::Number, 0xFFFF},
        {"entry", Kind::Text},
        {"after", Kind::Choice, 0, {"stopOnEntry", "call", "none"}},
        {"cleanStart", Kind::Bool},
    };
}

/// A `listings:` item given as a map.
inline Table commonListingKeys(const std::vector<const char*>& cpus) {
    return {{"path", Kind::Path}, {"cpu", Kind::Choice, 0, cpus}};
}

/// A `symbols:` item given as a map.
inline Table commonSymbolKeys(const std::vector<const char*>& cpus) {
    return {{"path", Kind::Path}, {"cpu", Kind::Choice, 0, cpus}};
}

/// `table` followed by `more`.
inline Table joined(Table table, const Table& more) {
    table.insert(table.end(), more.begin(), more.end());
    return table;
}

inline const Key* find(const Table& table, const std::string& name) {
    for (const Key& k : table)
        if (name == k.name) return &k;
    return nullptr;
}

/// The item table of a FileList key.
inline const Table& itemKeys(const Tables& tables, const Key& key) {
    return std::string(key.name) == "listings" ? tables.listing : tables.symbol;
}

/// What a Number, Choice or Bool key takes, e.g. "one of stopOnEntry,
/// call, none" (empty for any other kind).
inline std::string describe(const Key& key) {
    switch (key.kind) {
        case Kind::Number: {
            char hex[12];   // "&", up to 8 hex digits of a uint32_t, the NUL
            if (key.hex) {
                char lo[12];
                std::snprintf(lo, sizeof lo, "&%02X", key.min);
                std::snprintf(hex, sizeof hex, "&%02X", key.max);
                return std::string("a number from ") + lo + " to " + hex + " (&, 0x or $ for hex)";
            }
            if (key.max <= 0xFF)
                return "a number from " + std::to_string(key.min) + " to " + std::to_string(key.max) + " (&, 0x or $ for hex)";
            std::snprintf(hex, sizeof hex, "&%X", key.max);
            return std::string("a number up to ") + hex + " (&, 0x or $ for hex)";
        }
        case Kind::Choice: {
            std::string s = "one of ";
            for (size_t i = 0; i < key.choices.size(); i++) s += (i ? ", " : "") + std::string(key.choices[i]);
            return s;
        }
        case Kind::Bool: return "true or false";
        default: return {};
    }
}

/// Checks the text of a Number, Choice or Bool value (any other kind
/// passes). On failure `why` is describe(key).
inline bool checkScalar(const Key& key, const std::string& text, std::string* why) {
    bool ok = true;
    switch (key.kind) {
        case Kind::Number: {
            const auto v = calcu::formats::parseNumber(text);
            ok = v && *v >= static_cast<std::int64_t>(key.min) && *v <= static_cast<std::int64_t>(key.max);
            break;
        }
        case Kind::Choice:
            ok = false;
            for (const char* c : key.choices) ok = ok || text == c;
            break;
        case Kind::Bool: ok = text == "true" || text == "false"; break;
        default: break;
    }
    if (!ok) *why = describe(key);
    return ok;
}

/// The qualifier field of `key` at `value`.
inline Qualifier::Field qualifierField(const Key& key, uint32_t value) {
    std::string text = std::to_string(value);
    if (key.hex) {
        char hex[12];   // "0x", the hex digits of a uint32_t, the NUL
        std::snprintf(hex, sizeof hex, "0x%02x", value);
        text = hex;
    }
    return {key.name, text, std::string(key.qualifier) + text};
}

/// The qualifier field of a Choice `key` at `value`, one of its choices.
inline Qualifier::Field qualifierField(const Key& key, const std::string& value) {
    return {key.name, value, std::string(key.qualifier) + value};
}

} // namespace calcu::debugger::attach
