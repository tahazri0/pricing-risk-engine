#include "pre/engines/black_scholes.hpp"

#include <stdexcept>

namespace pre {

double black_scholes_price(const VanillaOption& o, const Market& m) {
  validate(o, m);
  if (o.maturity == 0.0 || m.vol == 0.0) {  // no randomness left: discounted payoff of the forward
    return payoff(o.type, m.spot * std::exp(-m.dividend * o.maturity),
                  o.strike * std::exp(-m.rate * o.maturity));
  }
  return black_scholes_formula<double>(o.type, m.spot, o.strike, o.maturity, m.rate, m.dividend,
                                       m.vol);
}

Greeks black_scholes_greeks(const VanillaOption& o, const Market& m) {
  validate(o, m);
  if (o.maturity == 0.0 || m.vol == 0.0)
    throw std::invalid_argument("black_scholes_greeks: vol and maturity must be positive");
  const double sqrt_t = std::sqrt(o.maturity);
  const double sd = m.vol * sqrt_t;
  const double d1 =
      (std::log(m.spot / o.strike) + (m.rate - m.dividend) * o.maturity) / sd + 0.5 * sd;
  const double d2 = d1 - sd;
  const double df = std::exp(-m.rate * o.maturity);
  const double dq = std::exp(-m.dividend * o.maturity);
  const double w = o.type == OptionType::Call ? 1.0 : -1.0;
  const double nd1 = math::norm_cdf(w * d1);
  const double nd2 = math::norm_cdf(w * d2);
  const double pdf = math::norm_pdf(d1);

  Greeks g;
  g.price = w * (m.spot * dq * nd1 - o.strike * df * nd2);
  g.delta = w * dq * nd1;
  g.gamma = dq * pdf / (m.spot * sd);
  g.vega = m.spot * dq * pdf * sqrt_t;
  g.theta = -m.spot * dq * pdf * m.vol / (2.0 * sqrt_t) - w * m.rate * o.strike * df * nd2 +
            w * m.dividend * m.spot * dq * nd1;
  g.rho = w * o.strike * o.maturity * df * nd2;
  return g;
}

}  // namespace pre
