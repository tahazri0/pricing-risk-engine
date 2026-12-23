#pragma once

#include "pre/instruments/option.hpp"

namespace pre {

struct PdeConfig {
  int space_steps = 400;  ///< rounded up to an even number so that the spot is a grid node
  int time_steps = 400;
  double width = 6.0;  ///< half-width of the grid, in standard deviations of ln S(T)
};

struct PdeResult {
  double price = 0.0;
  double delta = 0.0;
  double gamma = 0.0;
};

/// Black-Scholes PDE in x = ln S, Crank-Nicolson with four implicit half-steps at the start
/// (Rannacher) to damp the kink of the payoff. American exercise is a linear complementarity
/// problem at each step, solved directly by the Brennan-Schwartz algorithm.
[[nodiscard]] PdeResult pde_price(const VanillaOption& option, const Market& market,
                                  const PdeConfig& config = {});

}  // namespace pre
