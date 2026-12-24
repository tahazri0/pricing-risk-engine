#pragma once

#include <complex>
#include <span>
#include <vector>

#include "pre/engines/monte_carlo.hpp"
#include "pre/instruments/option.hpp"

namespace pre {

/// Heston (1993): the variance v of the underlying is itself random and pulled back to a mean.
///   dS / S = (r - q) dt + sqrt(v) dW1,   dv = kappa (theta - v) dt + sigma sqrt(v) dW2,
/// with correlation rho between W1 and W2.
struct HestonParams {
  double v0 = 0.04;     ///< variance today
  double kappa = 2.0;   ///< speed of the return to the mean
  double theta = 0.04;  ///< long-run variance
  double sigma = 0.5;   ///< vol of vol
  double rho = -0.7;

  /// Expected total variance up to time t.
  [[nodiscard]] double expected_variance(double t) const noexcept;
  /// Above 1, the variance never reaches zero (Feller condition).
  [[nodiscard]] double feller_ratio() const noexcept {
    return 2.0 * kappa * theta / (sigma * sigma);
  }
};

/// European prices for one maturity. The characteristic function is integrated once per strike but
/// evaluated once per maturity, which makes calibration to many strikes fast.
class HestonSlice {
 public:
  HestonSlice(const HestonParams& params, double maturity);

  /// Undiscounted call price for a forward of 1 and a strike of exp(log_moneyness).
  [[nodiscard]] double call(double log_moneyness) const;
  /// Black-Scholes vol of that price.
  [[nodiscard]] double implied_vol(double log_moneyness) const;

 private:
  double maturity_;
  double control_variance_;
  std::vector<double> nodes_;
  std::vector<std::complex<double>> values_;  ///< weighted integrand, without the strike factor
};

/// European price by Fourier integration. `market.vol` is ignored.
[[nodiscard]] double heston_price(const VanillaOption& option, const Market& market,
                                  const HestonParams& params);

/// European price by simulation, with Andersen's quadratic-exponential (QE) scheme.
[[nodiscard]] McResult mc_heston(const VanillaOption& option, const Market& market,
                                 const HestonParams& params, int steps, const McConfig& config);

struct VolQuote {
  double log_moneyness = 0.0;
  double maturity = 0.0;
  double vol = 0.0;
  double weight = 1.0;
};

struct HestonFit {
  HestonParams params;
  double rmse = 0.0;  ///< unweighted, in implied vol
  int iterations = 0;
  bool converged = false;
};

/// Least squares on the whole surface at once: five parameters for every strike and maturity.
/// Quotes of one maturity must be contiguous.
[[nodiscard]] HestonFit calibrate_heston(std::span<const VolQuote> quotes);

}  // namespace pre
