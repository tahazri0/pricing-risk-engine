#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "pre/instruments/option.hpp"

namespace pre::risk {

/// Position of the seller just after the trade of one date.
struct HedgeStep {
  double spot = 0.0;
  double shares = 0.0;
  double cash = 0.0;
  double option = 0.0;  ///< value of the option sold; its payoff at the last date
  [[nodiscard]] double pnl() const noexcept { return cash + shares * spot - option; }
};

/// Final P&L of selling one European option at its Black-Scholes price and delta-hedging it at
/// each point of `path` but the last. The points are equally spaced from today to maturity.
/// `market` gives the spot, rate, dividend yield and the vol used to price and to hedge.
/// Each trade in the underlying costs `cost_rate` times its value. When `trace` is given, it
/// receives the position at every date.
[[nodiscard]] double hedge_pnl(std::span<const double> path, const VanillaOption& option,
                               const Market& market, double cost_rate = 0.0,
                               std::vector<HedgeStep>* trace = nullptr);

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
