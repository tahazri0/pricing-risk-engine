#include "pre/vol/svi.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

#include "pre/math/linear_algebra.hpp"

namespace pre {
namespace {

constexpr double kMaxWingSlope = 2.0;

/// Unconstrained vector -> admissible parameters. x[0] is the log of the minimum variance and x[1]
/// sets the steeper wing, of slope b (1 + |rho|). Lee (2004) proved that total variance cannot grow
/// faster than 2 |k|; without that bound the fit can run off to b = infinity, rho = 1, which still
/// matches the quotes but means nothing beyond them. For the same reason the centre m must stay
/// among the quoted strikes: this costs at most 0.02 vol points on SPY.
SviParams decode(const std::vector<double>& x, double k_min, double k_max) {
  SviParams p;
  p.rho = std::tanh(x[2]);
  p.b = kMaxWingSlope / (1.0 + std::exp(-x[1])) / (1.0 + std::abs(p.rho));
  p.m = k_min + (k_max - k_min) / (1.0 + std::exp(-x[3]));
  p.s = std::exp(x[4]);
  p.a = std::exp(x[0]) - p.b * p.s * std::sqrt(1.0 - p.rho * p.rho);
  return p;
}

}  // namespace

double SviParams::total_variance(double k) const noexcept {
  const double y = k - m;
  return a + b * (rho * y + std::sqrt(y * y + s * s));
}

double SviParams::butterfly_g(double k) const noexcept {
  const double y = k - m;
  const double root = std::sqrt(y * y + s * s);
  const double w = a + b * (rho * y + root);
  const double w1 = b * (rho + y / root);
  const double w2 = b * s * s / (root * root * root);
  const double h = 1.0 - 0.5 * k * w1 / w;
  return h * h - 0.25 * w1 * w1 * (1.0 / w + 0.25) + 0.5 * w2;
}

SviFit calibrate_svi(std::span<const double> k, std::span<const double> vols, double maturity,
                     std::span<const double> weights) {
  const std::size_t n = k.size();
  if (n < 5 || vols.size() != n || (!weights.empty() && weights.size() != n))
    throw std::invalid_argument("calibrate_svi: need at least 5 points of matching sizes");
  if (!(maturity > 0.0)) throw std::invalid_argument("calibrate_svi: maturity must be positive");

  const double k_min = *std::min_element(k.begin(), k.end());
  const double k_max = *std::max_element(k.begin(), k.end());
  if (!(k_max > k_min)) throw std::invalid_argument("calibrate_svi: strikes must differ");

  const auto residuals = [&](const std::vector<double>& x) {
    const SviParams p = decode(x, k_min, k_max);
    std::vector<double> r(n);
    for (std::size_t i = 0; i < n; ++i) {
      const double model = std::sqrt(std::max(p.total_variance(k[i]), 0.0) / maturity);
      r[i] = (weights.empty() ? 1.0 : std::sqrt(weights[i])) * (model - vols[i]);
    }
    return r;
  };

  const auto logit = [](double fraction) {
    const double u = std::clamp(fraction, 1e-6, 0.9);
    return std::log(u / (1.0 - u));
  };
  const std::size_t lowest =
      static_cast<std::size_t>(std::min_element(vols.begin(), vols.end()) - vols.begin());
  const double w_min = std::max(vols[lowest] * vols[lowest] * maturity, 1e-8);
  const double scale = std::max(0.05, 0.25 * (k_max - k_min));
  math::LeastSquaresResult best;
  best.cost = std::numeric_limits<double>::infinity();
  for (const double rho : {-0.7, -0.3, 0.3}) {
    for (const double s : {0.3 * scale, scale}) {
      auto fit = math::levenberg_marquardt(
          residuals,
          {std::log(0.9 * w_min), logit(w_min / s * (1.0 + std::abs(rho)) / kMaxWingSlope),
           std::atanh(rho), logit((k[lowest] - k_min) / (k_max - k_min)), std::log(s)});
      if (fit.cost < best.cost) best = std::move(fit);
    }
  }

  SviFit out;
  out.params = decode(best.x, k_min, k_max);
  out.converged = best.converged;
  double sum = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const double e = std::sqrt(out.params.total_variance(k[i]) / maturity) - vols[i];
    sum += e * e;
  }
  out.rmse = std::sqrt(sum / static_cast<double>(n));
  return out;
}

VolSurface::VolSurface(double flat_vol)
    : maturities_{1.0}, slices_{SviParams{flat_vol * flat_vol, 0.0, 0.0, 0.0, 1.0}} {}

VolSurface::VolSurface(std::vector<double> maturities, std::vector<SviParams> slices)
    : maturities_(std::move(maturities)), slices_(std::move(slices)) {
  if (maturities_.empty() || maturities_.size() != slices_.size())
    throw std::invalid_argument("VolSurface: sizes must match and be non-zero");
  if (!(maturities_.front() > 0.0))
    throw std::invalid_argument("VolSurface: maturities must be positive");
  for (std::size_t i = 1; i < maturities_.size(); ++i)
    if (!(maturities_[i] > maturities_[i - 1]))
      throw std::invalid_argument("VolSurface: maturities must be strictly increasing");
}

double VolSurface::vol(double k, double t) const {
  // Outside the quoted expiries the implied vol, not the variance, is held constant.
  if (t <= maturities_.front())
    return std::sqrt(slices_.front().total_variance(k) / maturities_.front());
  if (t >= maturities_.back())
    return std::sqrt(slices_.back().total_variance(k) / maturities_.back());
  const auto it = std::upper_bound(maturities_.begin(), maturities_.end(), t);
  const auto i = static_cast<std::size_t>(it - maturities_.begin());
  const double u = (t - maturities_[i - 1]) / (maturities_[i] - maturities_[i - 1]);
  const double w = (1.0 - u) * slices_[i - 1].total_variance(k) + u * slices_[i].total_variance(k);
  return std::sqrt(w / t);
}

double VolSurface::min_butterfly(double k_min, double k_max, int points) const {
  double worst = std::numeric_limits<double>::infinity();
  for (const SviParams& p : slices_)
    for (int i = 0; i < points; ++i)
      worst = std::min(worst, p.butterfly_g(k_min + (k_max - k_min) * i / (points - 1)));
  return worst;
}

double VolSurface::min_calendar(double k_min, double k_max, int points) const {
  double worst = std::numeric_limits<double>::infinity();
  for (std::size_t j = 1; j < slices_.size(); ++j)
    for (int i = 0; i < points; ++i) {
      const double k = k_min + (k_max - k_min) * i / (points - 1);
      worst = std::min(worst, slices_[j].total_variance(k) - slices_[j - 1].total_variance(k));
    }
  return worst;
}

}  // namespace pre
