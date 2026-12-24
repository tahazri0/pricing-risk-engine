#include "pre/risk/hedging.hpp"

#include <cmath>
#include <stdexcept>
#include <vector>

#include "pre/engines/black_scholes.hpp"
#include "pre/engines/pair_statistics.hpp"
#include "pre/math/parallel.hpp"

namespace pre::risk {

double hedge_pnl(std::span<const double> path, const VanillaOption& option, const Market& market,
                 double cost_rate, std::vector<HedgeStep>* trace) {
  if (path.size() < 2) throw std::invalid_argument("hedge_pnl: need at least two dates");
  if (option.exercise != Exercise::European)
    throw std::invalid_argument("hedge_pnl: European exercise only");
  const std::size_t steps = path.size() - 1;
  const double dt = option.maturity / static_cast<double>(steps);
  const double interest = std::exp(market.rate * dt);
  const double dividend = std::expm1(market.dividend * dt);

  VanillaOption remaining = option;
  Market now = market;
  double cash = 0.0, shares = 0.0;
  for (std::size_t i = 0; i < steps; ++i) {
    now.spot = path[i];
    remaining.maturity = option.maturity - static_cast<double>(i) * dt;
    const Greeks g = black_scholes_greeks(remaining, now);
    if (i == 0) {
      cash = g.price;  // premium received
    } else {
      cash = cash * interest + shares * path[i] * dividend;
    }
    const double trade = g.delta - shares;
    cash -= trade * path[i] + cost_rate * std::abs(trade) * path[i];
    shares = g.delta;
    if (trace != nullptr) trace->push_back({path[i], shares, cash, g.price});
  }
  const double last = path[steps];
  cash = cash * interest + shares * last * dividend;
  const HedgeStep end{last, shares, cash, payoff(option.type, last, option.strike)};
  if (trace != nullptr) trace->push_back(end);
  return end.pnl();
}

HedgingResult simulate_hedging(const VanillaOption& option, const Market& market,
                               const HedgingConfig& c) {
  if (c.rebalances < 1 || c.paths < 2 || !(c.realized_vol >= 0.0) || !(c.cost_rate >= 0.0))
    throw std::invalid_argument("simulate_hedging: invalid configuration");
  const double dt = option.maturity / c.rebalances;
  const double drift = (c.drift - market.dividend - 0.5 * c.realized_vol * c.realized_vol) * dt;
  const double sd = c.realized_vol * std::sqrt(dt);
  const auto simulate = [&](math::NormalGenerator& normal, std::size_t n) {
    PairStatistics stats;
    std::vector<double> path(static_cast<std::size_t>(c.rebalances) + 1);
    path[0] = market.spot;
    for (std::size_t k = 0; k < n; ++k) {
      for (std::size_t i = 1; i < path.size(); ++i)
        path[i] = path[i - 1] * std::exp(drift + sd * normal());
      stats.add(hedge_pnl(path, option, market, c.cost_rate), 0.0);
    }
    return stats;
  };
  const PairStatistics stats = math::simulate_blocks(c.paths, c.seed, c.threads, simulate);
  return {stats.mean(), stats.std_dev(), stats.plain().std_error};
}

}  // namespace pre::risk
