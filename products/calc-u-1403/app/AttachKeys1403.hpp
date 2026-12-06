#pragma once
#include "debugger/AttachKeys.hpp"

// ── Calc-U-1403's attach keys ───────────────────────────────────────────
//
// The tables of the library's attach keys (debugger/AttachKeys.hpp), for a
// DAP launch configuration and a preset's `debug:` block (docs/DAP.md, the
// Calc-U-1403 section): `model` names a model of the product's catalogue
// (the machine of a set-up without a preset), `cpu` the one CPU
// (`sc61860`), and the qualifier field is the SC61860 target's `bank`, the
// ROM bank latched at 3C00 (08-0B), for a listing or symbols of a ROM bank.
// A program goes into RAM: its keys take no bank.

namespace c1403 {

const calcu::debugger::attach::Tables& attachKeys1403();

} // namespace c1403
