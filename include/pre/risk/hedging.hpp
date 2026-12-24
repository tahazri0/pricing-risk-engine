#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "pre/instruments/option.hpp"

namespace pre::risk {

/// Final P&L of selling one European option at its Black-Scholes price and delta-hedging it at
/// each point of `path` but the last. The points are equally spaced from today to maturity.
/// `market` gives the spot, rate, dividend yield and the vol used to price and to hedge.
/// Each trade in the underlying costs `cost_rate` times its value.
[[nodiscard]] double hedge_pnl(std::span<const double> path, const VanillaOption& option,
                               const Market& market, double cost_rate = 0.0);

struct HedgingConfig {
  int rebalances = 252;
  double realized_vol = 0.20;  ///< vol at which the underlying really moves
  double drift = 0.05;         ///< its real expected return
  double cost_rate = 0.0;
  std::size_t paths = 100'000;
  std::uint64_t seed = 42;
  unsigned threads = 1;
};

struct HedgingResult {
  double mean = 0.0;
  double std_dev = 0.0;
  double std_error = 0.0;  ///< of the mean
};

/// Distribution of hedge_pnl over simulated geometric Brownian paths.
[[nodiscard]] HedgingResult simulate_hedging(const VanillaOption& option, const Market& market,
                                             const HedgingConfig& config);

}  // namespace pre::risk
