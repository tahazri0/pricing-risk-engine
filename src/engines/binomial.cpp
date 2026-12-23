#include "pre/engines/binomial.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "pre/engines/black_scholes.hpp"

namespace pre {

double binomial_price(const VanillaOption& o, const Market& m, int steps) {
  validate(o, m);
  if (steps < 1) throw std::invalid_argument("binomial_price: steps must be positive");
  if (o.maturity == 0.0) return payoff(o.type, m.spot, o.strike);
  if (m.vol == 0.0) throw std::invalid_argument("binomial_price: vol must be positive");

  const double dt = o.maturity / steps;
  const double u = std::exp(m.vol * std::sqrt(dt));
  const double d = 1.0 / u;
  const double p = (std::exp((m.rate - m.dividend) * dt) - d) / (u - d);
  if (!(p > 0.0 && p < 1.0))
    throw std::invalid_argument("binomial_price: too few steps, probability outside (0, 1)");
  const double df = std::exp(-m.rate * dt);
  const double pu = df * p;
  const double pd = df * (1.0 - p);

  // spots[k] = S * u^(k - steps). Node (i, j), j up moves out of i, has spot spots[2j - i + steps].
  const auto n = static_cast<std::size_t>(steps);
  std::vector<double> intrinsic(2 * n + 1);
  const double log_u = std::log(u);
  for (std::size_t k = 0; k <= 2 * n; ++k) {
    const double exponent = static_cast<double>(k) - static_cast<double>(n);
    intrinsic[k] = payoff(o.type, m.spot * std::exp(exponent * log_u), o.strike);
  }
  std::vector<double> value(n + 1);
  for (std::size_t j = 0; j <= n; ++j) value[j] = intrinsic[2 * j];

  const bool american = o.exercise == Exercise::American;
  for (std::size_t i = n; i-- > 0;) {
    for (std::size_t j = 0; j <= i; ++j) {
      value[j] = pu * value[j + 1] + pd * value[j];
      if (american) value[j] = std::max(value[j], intrinsic[2 * j + n - i]);
    }
  }
  return value[0];
}

}  // namespace pre
