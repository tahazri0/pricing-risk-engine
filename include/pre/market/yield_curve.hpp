#pragma once

#include <vector>

namespace pre {

/// Zero-coupon curve. Interpolates r(t) * t linearly, i.e. piecewise-constant forward rates,
/// and extends the first and last zero rates flat.
class YieldCurve {
 public:
  explicit YieldCurve(double flat_rate);
  YieldCurve(std::vector<double> times, std::vector<double> zero_rates);

  [[nodiscard]] double zero_rate(double t) const;
  [[nodiscard]] double discount(double t) const;
  [[nodiscard]] double forward_rate(double t1, double t2) const;

 private:
  std::vector<double> times_;
  std::vector<double> rates_;
};

}  // namespace pre
