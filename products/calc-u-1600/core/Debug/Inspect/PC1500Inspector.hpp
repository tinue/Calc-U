#pragma once
#include <string>
#include <vector>

#include "Inspector.hpp"

class PC1500Machine;

// ── PC-1500 / PC-1500A inspector views (Inspector.hpp) ───────────────────
//
// Run under the machine lock, like the PC-1600's:
//
//   machine.debugInspect([&](const PC1500Machine& m) { return inspect::pc1500View(m, v); });
//
// Sources: Ref/Firmware/PC-1500-BASIC-Pointers.md and
// Memory/PC-1500-Address-Decoding.md; names as in the ROM disassembly's
// PC-1500.lib, CE-150.lib and CE-158.lib.
namespace inspect {

std::vector<std::string> pc1500View(const PC1500Machine& m, View v);

/// The INSPECTOR's menu: Pointers, the Memory ▾ entries, the Dump ▾ entries.
std::vector<calcu::debugger::InspectorEntry> pc1500Menu(const PC1500Machine& m);

}  // namespace inspect
