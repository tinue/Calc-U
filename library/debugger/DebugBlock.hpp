#pragma once
#include <memory>
#include <string>
#include <variant>

#include "debugger/AttachKeys.hpp"
#include "formats/Yaml.hpp"
#include "presets/Reader.hpp"
#include "presets/Vocabulary.hpp"

// ── A preset's `debug:` block ─────────────────────────────────────────
//
// The header key `debug:` of a project preset: the debugger's settings next
// to the machine the preset sets up (docs/formats/preset.md §3.4). The keys
// are the product's attach keys (AttachKeys.hpp) in their camelCase; the
// block is checked when the preset is read (an error starts with `debug:`),
// its paths resolved from the preset's folder, and kept for the debugger. A
// load does nothing with it: the debugger asks for it (debugBlockOf). A
// product with a debugger adds debugBlockKey() to its preset vocabulary.

namespace calcu::debugger {

inline constexpr const char* kDebugKey = "debug";

struct DebugBlock final : calcu::presets::ProductValue {
    calcu::formats::YamlNode node;   // the block, every path resolved
};

// The header key `debug:`, its block checked against the `keys` of the preset's model (an error given
// through the read's context) and kept for debugBlockOf.
calcu::presets::HeaderKeyDef debugBlockKey(attach::TablesOf keys);

// The `debug:` block of the preset `ref` for the debugger: read by the library's reader with the product's vocabulary. The
// block (null when the preset has none), or the read error.
std::variant<std::shared_ptr<const DebugBlock>, std::string> debugBlockOf(const std::string& ref,
                                                                          const calcu::presets::ReadSetup&,
                                                                          const calcu::presets::PresetBundle* bundle);

} // namespace calcu::debugger
