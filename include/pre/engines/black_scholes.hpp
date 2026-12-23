#pragma once

#include <cmath>

#include "pre/instruments/option.hpp"
#include "pre/math/normal.hpp"

namespace pre {

/// Sensitivities in raw units: vega and rho per 1.00 of vol or rate, theta per year.
struct Greeks {
  double price = 0.0;
  double delta = 0.0;
  double gamma = 0.0;
  double vega = 0.0;
  double theta = 0.0;
  double rho = 0.0;
};

/// Black-Scholes formula for any number type. With T = double it returns a price; with
/// T = aad::Number the same code also records what is needed for the derivatives.
/// Requires vol > 0 and maturity > 0.
template <class T>
[[nodiscard]] T black_scholes_formula(OptionType type, const T& spot, double strike,
                                      const T& maturity, const T& rate, const T& dividend,
                                      const T& vol) {
  using math::norm_cdf;
  using std::exp;
  using std::log;
  using std::sqrt;
  const T sd = vol * sqrt(maturity);
  const T d1 = (log(spot / strike) + (rate - dividend) * maturity) / sd + 0.5 * sd;
  const T d2 = d1 - sd;
  const T fwd_leg = spot * exp(-dividend * maturity);
  const T cash_leg = strike * exp(-rate * maturity);
  if (type == OptionType::Call) return fwd_leg * norm_cdf(d1) - cash_leg * norm_cdf(d2);
  return cash_leg * norm_cdf(-d2) - fwd_leg * norm_cdf(-d1);
}

/// European price. Handles the limits vol = 0 and maturity = 0.
[[nodiscard]] double black_scholes_price(const VanillaOption& option, const Market& market);

/// European price and closed-form greeks. Requires vol > 0 and maturity > 0.
[[nodiscard]] Greeks black_scholes_greeks(const VanillaOption& option, const Market& market);

}  // namespace pre
