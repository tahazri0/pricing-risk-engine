#pragma once

#include <algorithm>
#include <cmath>

#include "pre/engines/monte_carlo.hpp"

namespace pre {

/// Running means and co-moments of (payoff y, control x), by Welford's algorithm.
class PairStatistics {
 public:
  void add(double y, double x) {
    n_ += 1.0;
    const double dy = y - mean_y_;
    const double dx = x - mean_x_;
    mean_y_ += dy / n_;
    mean_x_ += dx / n_;
    yy_ += dy * (y - mean_y_);
    xx_ += dx * (x - mean_x_);
    xy_ += dx * (y - mean_y_);
  }

  /// Adds the samples of another object, as if they had been added one by one.
  void merge(const PairStatistics& o) {
    const double n = n_ + o.n_;
    if (n == 0.0) return;
    const double dy = o.mean_y_ - mean_y_;
    const double dx = o.mean_x_ - mean_x_;
    const double w = n_ * o.n_ / n;
    yy_ += o.yy_ + dy * dy * w;
    xx_ += o.xx_ + dx * dx * w;
    xy_ += o.xy_ + dx * dy * w;
    mean_y_ += dy * o.n_ / n;
    mean_x_ += dx * o.n_ / n;
    n_ = n;
  }

  [[nodiscard]] double mean() const { return mean_y_; }
  [[nodiscard]] double std_dev() const { return std::sqrt(yy_ / (n_ - 1.0)); }

  [[nodiscard]] McResult plain() const { return {mean_y_, std::sqrt(yy_ / (n_ - 1.0) / n_)}; }

  /// Regression-optimal control variate, given the exact mean of x.
  [[nodiscard]] McResult controlled(double exact_mean_x) const {
    if (xx_ == 0.0) return plain();
    const double beta = xy_ / xx_;
    const double residual = std::max(yy_ - beta * xy_, 0.0);
    return {mean_y_ - beta * (mean_x_ - exact_mean_x), std::sqrt(residual / (n_ - 2.0) / n_)};
  }

 private:
  double n_ = 0.0, mean_y_ = 0.0, mean_x_ = 0.0, yy_ = 0.0, xx_ = 0.0, xy_ = 0.0;
};

}  // namespace pre
