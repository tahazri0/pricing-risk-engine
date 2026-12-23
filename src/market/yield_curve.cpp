#include "pre/market/yield_curve.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace pre {

YieldCurve::YieldCurve(double flat_rate) : times_{1.0}, rates_{flat_rate} {}

YieldCurve::YieldCurve(std::vector<double> times, std::vector<double> zero_rates)
    : times_(std::move(times)), rates_(std::move(zero_rates)) {
  if (times_.empty() || times_.size() != rates_.size())
    throw std::invalid_argument("YieldCurve: sizes must match and be non-zero");
  if (!(times_.front() > 0.0)) throw std::invalid_argument("YieldCurve: times must be positive");
  for (std::size_t i = 1; i < times_.size(); ++i)
    if (!(times_[i] > times_[i - 1]))
      throw std::invalid_argument("YieldCurve: times must be strictly increasing");
}

double YieldCurve::zero_rate(double t) const {
  if (t <= times_.front()) return rates_.front();
  if (t >= times_.back()) return rates_.back();
  const auto it = std::upper_bound(times_.begin(), times_.end(), t);
  const auto i = static_cast<std::size_t>(it - times_.begin());
  const double w = (t - times_[i - 1]) / (times_[i] - times_[i - 1]);
  return ((1.0 - w) * rates_[i - 1] * times_[i - 1] + w * rates_[i] * times_[i]) / t;
}

double YieldCurve::discount(double t) const { return std::exp(-zero_rate(t) * t); }

double YieldCurve::forward_rate(double t1, double t2) const {
  if (!(t2 > t1)) throw std::invalid_argument("forward_rate: need t2 > t1");
  return (zero_rate(t2) * t2 - zero_rate(t1) * t1) / (t2 - t1);
}

}  // namespace pre
