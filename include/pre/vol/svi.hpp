#pragma once

#include <span>
#include <vector>

namespace pre {

/// Gatheral's raw SVI slice: total variance w(k) = a + b (rho (k - m) + sqrt((k - m)^2 + s^2)),
/// where k = ln(K / F) and w = implied vol^2 * T.
struct SviParams {
  double a = 0.0;
  double b = 0.0;
  double rho = 0.0;
  double m = 0.0;
  double s = 0.0;

  [[nodiscard]] double total_variance(double k) const noexcept;
  /// Gatheral-Jacquier g(k). The slice has no butterfly arbitrage where g >= 0.
  [[nodiscard]] double butterfly_g(double k) const noexcept;
};

struct SviFit {
  SviParams params;
  double rmse = 0.0;  ///< root mean square error, in implied vol
  bool converged = false;
};

/// Weighted least squares on implied vols, from several starting points.
/// The parameters are transformed so that b > 0, |rho| < 1, s > 0 and w > 0 always hold.
[[nodiscard]] SviFit calibrate_svi(std::span<const double> log_moneyness,
                                   std::span<const double> implied_vols, double maturity,
                                   std::span<const double> weights = {});

/// One SVI slice per expiry. Between expiries, total variance is linear in time at constant k.
class VolSurface {
 public:
  explicit VolSurface(double flat_vol);
  VolSurface(std::vector<double> maturities, std::vector<SviParams> slices);

  [[nodiscard]] double vol(double log_moneyness, double maturity) const;

  /// Smallest butterfly g(k), over all slices, on [k_min, k_max]. Negative means arbitrage.
  [[nodiscard]] double min_butterfly(double k_min, double k_max, int points = 201) const;
  /// Smallest increase of total variance between consecutive slices. Negative means arbitrage.
  [[nodiscard]] double min_calendar(double k_min, double k_max, int points = 201) const;

 private:
  std::vector<double> maturities_;
  std::vector<SviParams> slices_;
};

}  // namespace pre
