#pragma once

#include <optional>

#include "pre/instruments/option.hpp"

namespace pre {

/// Volatility at which the model returns `price`, or nullopt when the price breaks the
/// no-arbitrage bounds. European options use the Black-Scholes formula, American options a CRR
/// tree with `tree_steps` steps. `market.vol` is ignored.
[[nodiscard]] std::optional<double> implied_vol(double price, const VanillaOption& option,
                                                Market market, int tree_steps = 201);

}  // namespace pre
