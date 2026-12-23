#pragma once

#include "pre/instruments/option.hpp"

namespace pre {

/// Cox-Ross-Rubinstein tree, European or American. Cost grows as steps^2.
[[nodiscard]] double binomial_price(const VanillaOption& option, const Market& market, int steps);

}  // namespace pre
