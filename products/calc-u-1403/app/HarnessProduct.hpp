#pragma once
#include "harness/Product.hpp"
#include <memory>

// Calc-U-1403 in the harness `calcu` (app/HarnessProduct.cpp).

namespace c1403 {

/// The factory registered with calcu_harness_add_product (CMakeLists.txt).
std::unique_ptr<calcu::harness::HarnessProduct> makeHarnessProduct();

} // namespace c1403
