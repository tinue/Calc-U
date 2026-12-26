#pragma once
#include <vector>

#include "debugger/AttachKeys.hpp"

// ── Calc-U-1600's attach keys ────────────────────────────────────────────
//
// The tables of the library's attach keys (debugger/AttachKeys.hpp) for
// the PC-1500 and PC-1600 (help/07-debugger.md): `cpu` names a CPU, and
// the qualifier fields are the Z-80's page bank (`bank`, page B's bank 3
// as its ROM halves 3a and 3b) and the LH580x's ME, PU and PV.
namespace debug::attach {

using calcu::debugger::attach::Kind;
using calcu::debugger::attach::Table;
using calcu::debugger::attach::commonBlockKeys;
using calcu::debugger::attach::commonListingKeys;
using calcu::debugger::attach::commonProgramKeys;
using calcu::debugger::attach::commonSymbolKeys;
using calcu::debugger::attach::joined;

inline const std::vector<const char*> kCpus{"lh5801", "z80", "lh5803"};
/// The Z-80's page banks as its qualifier writes them; 3a and 3b are page
/// B's bank 3, plain 3 the bank 3 of page C.
inline const std::vector<const char*> kBanks{"0", "1", "2", "3", "3a", "3b", "4", "5", "6", "7"};

/// The qualifier fields, in `program:` and in the `listings:` and
/// `symbols:` items.
inline const Table kQualifierKeys{
    {"bank", Kind::Choice, 0, kBanks, "bank "},
    {"me", Kind::Number, 1, {}, "me"},
    {"pu", Kind::Number, 1, {}, "pu="},
    {"pv", Kind::Number, 1, {}, "pv="},
};

inline const std::vector<const char*> kModels{"PC-1500", "PC-1500A", "PC-1500D", "PC-1501", "PC-1600"};

inline const Table kBlockKeys = joined({{"model", Kind::Choice, 0, kModels}}, commonBlockKeys());
inline const Table kProgramKeys = joined(commonProgramKeys(kCpus), kQualifierKeys);
inline const Table kListingKeys = joined(commonListingKeys(kCpus), kQualifierKeys);
inline const Table kSymbolKeys = joined(commonSymbolKeys(kCpus), kQualifierKeys);

inline const calcu::debugger::attach::Tables kTables{kBlockKeys, kProgramKeys, kListingKeys, kSymbolKeys};

} // namespace debug::attach
