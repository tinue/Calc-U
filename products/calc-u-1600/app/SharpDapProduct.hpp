#pragma once
#include "dap/DapProduct.hpp"

// Calc-U-1600's DAP server (library/dap/): the requests c1600/load,
// c1600/reset, c1600/display-text and c1600/quit of its VS Code extension,
// the CPUs of a configuration (`lh5801`, `z80`, `lh5803`), cuasm's debug info
// as listings, Build & Load as Load Program… loads machine code (CALL or XCALL to
// start), and the display as the harness's `display-text` reads it.

namespace cu1600 {

const calcu::dap::DapProduct& sharpDapProduct();

} // namespace cu1600
