#include "pre/vol/implied_vol.hpp"

#include <algorithm>
#include <cmath>

#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"
#include "pre/math/root_finding.hpp"

namespace pre {

std::optional<double> implied_vol(double price, const VanillaOption& o, Market m, int tree_steps) {
  m.vol = 0.0;
  validate(o, m);
  if (!(o.maturity > 0.0) || !std::isfinite(price)) return std::nullopt;
  constexpr double max_vol = 5.0;

  if (o.exercise == Exercise::European) {
    const auto error = [&](double vol) {
      m.vol = vol;
      return black_scholes_price(o, m) - price;
    };
    const auto vega = [&](double vol) {
      m.vol = vol;
      return black_scholes_greeks(o, m).vega;
    };
    if (!(error(0.0) < 0.0 && error(max_vol) > 0.0)) return std::nullopt;
    const auto r = math::newton_safe(error, vega, 0.0, max_vol);
    return r.converged ? std::optional(r.root) : std::nullopt;
  }

  // The tree needs exp(|r - q| dt) < exp(vol sqrt(dt)): that sets the lowest usable vol.
  const double dt = o.maturity / tree_steps;
  const double min_vol = std::max(1e-3, 1.01 * std::abs(m.rate - m.dividend) * std::sqrt(dt));
  const auto error = [&](double vol) {
    m.vol = vol;
    return binomial_price(o, m, tree_steps) - price;
  };
  if (!(error(min_vol) < 0.0 && error(max_vol) > 0.0)) return std::nullopt;
  const auto r = math::brent(error, min_vol, max_vol, 1e-9);
  return r.converged ? std::optional(r.root) : std::nullopt;
}

}  // namespace pre
