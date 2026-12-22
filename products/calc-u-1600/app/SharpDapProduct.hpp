#pragma once
#include "DisplayFont1403.hpp"
#include "dap/DapProduct.hpp"

// Calc-U-1600's DAP server (library/dap/): the requests c1600/load,
// c1600/reset, c1600/display-text and c1600/quit of its VS Code extension,
// the CPUs of a configuration (`lh5801`, `z80`, `lh5803`, `sc61860`), cuasm's
// debug info as listings, Build & Load as Load Program… loads machine code
// (CALL or XCALL to start) with the loader of the running model, and the
// display as the harness's `display-text` reads it. A client that names
// itself `c1403` gets its requests and the hello under that prefix.

namespace cu1600 {

// `font`: the SC61860 models' display font; it outlives the product.
calcu::dap::DapProduct sharpDapProduct(const c1403::DisplayFont1403& font);

} // namespace cu1600
