#pragma once
#include <vector>

#include "debugger/AttachKeys.hpp"

// ── Calc-U-1600's attach keys ────────────────────────────────────────────
//
// The tables of the library's attach keys (debugger/AttachKeys.hpp) for
// the PC-1500 and PC-1600 (help/07-debugger.md): `cpu` names a CPU, and
// the qualifier fields are the Z-80's page bank (`bank`) and the LH580x's
// ME, PU and PV.
namespace debug::attach {

using calcu::debugger::attach::Kind;
using calcu::debugger::attach::Table;

inline const std::vector<const char*> kCpus{"lh5801", "z80", "lh5803"};

/// The top level of the attach configuration.
inline const Table kBlockKeys{
    {"reset", Kind::Choice, 0, {"none", "reset", "allReset"}},
    {"stopOnEntry", Kind::Bool},
    {"command", Kind::Text},
    {"program", Kind::Map},
    {"listings", Kind::FileList},
    {"symbols", Kind::FileList},
    {"boot", Kind::Choice, 0, {"debug"}},
    {"romSources", Kind::Folders},
};

/// `program:` -- the program to load.
inline const Table kProgramKeys{
    {"bin", Kind::Path},
    {"listing", Kind::Path},
    {"source", Kind::Path},
    {"symbols", Kind::PathList},
    {"cpu", Kind::Choice, 0, kCpus},
    {"address", Kind::Number, 0xFFFF},
    {"entry", Kind::Text},
    {"after", Kind::Choice, 0, {"stopOnEntry", "call", "none"}},
    {"cleanStart", Kind::Bool},
    {"bank", Kind::Number, 7, {}, "bank "},
    {"me", Kind::Number, 1, {}, "me"},
    {"pu", Kind::Number, 1, {}, "pu="},
    {"pv", Kind::Number, 1, {}, "pv="},
};

/// A `listings:` item given as a map.
inline const Table kListingKeys{
    {"path", Kind::Path},
    {"source", Kind::Path},
    {"cpu", Kind::Choice, 0, kCpus},
    {"bank", Kind::Number, 7, {}, "bank "},
    {"me", Kind::Number, 1, {}, "me"},
    {"pu", Kind::Number, 1, {}, "pu="},
    {"pv", Kind::Number, 1, {}, "pv="},
};

/// A `symbols:` item given as a map.
inline const Table kSymbolKeys{
    {"path", Kind::Path},
    {"cpu", Kind::Choice, 0, kCpus},
    {"bank", Kind::Number, 7, {}, "bank "},
    {"me", Kind::Number, 1, {}, "me"},
    {"pu", Kind::Number, 1, {}, "pu="},
    {"pv", Kind::Number, 1, {}, "pv="},
};

inline const calcu::debugger::attach::Tables kTables{kBlockKeys, kProgramKeys, kListingKeys, kSymbolKeys};

} // namespace debug::attach
