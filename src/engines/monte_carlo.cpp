#include "pre/engines/monte_carlo.hpp"

#include <cmath>
#include <stdexcept>
#include <vector>

#include "pre/math/normal.hpp"
#include "pre/math/random.hpp"

namespace pre {
namespace {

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

void check(const VanillaOption& o, const Market& m, const McConfig& c) {
  validate(o, m);
  if (o.exercise != Exercise::European)
    throw std::invalid_argument("Monte Carlo: European exercise only");
  if (!(o.maturity > 0.0)) throw std::invalid_argument("Monte Carlo: maturity must be positive");
  if (c.samples < 3) throw std::invalid_argument("Monte Carlo: need at least 3 samples");
}

}  // namespace

McResult mc_european(const VanillaOption& o, const Market& m, const McConfig& c) {
  check(o, m, c);
  const double drift = (m.rate - m.dividend - 0.5 * m.vol * m.vol) * o.maturity;
  const double sd = m.vol * std::sqrt(o.maturity);
  const double df = std::exp(-m.rate * o.maturity);
  math::NormalGenerator normal(c.seed);
  PairStatistics stats;
  for (std::size_t i = 0; i < c.samples; ++i) {
    const double z = normal();
    double spot = m.spot * std::exp(drift + sd * z);
    double y = payoff(o.type, spot, o.strike);
    if (c.antithetic) {
      const double mirror = m.spot * std::exp(drift - sd * z);
      y = 0.5 * (y + payoff(o.type, mirror, o.strike));
      spot = 0.5 * (spot + mirror);
    }
    stats.add(df * y, df * spot);
  }
  return c.control_variate ? stats.controlled(m.spot * std::exp(-m.dividend * o.maturity))
                           : stats.plain();
}

double geometric_asian_price(const VanillaOption& o, const Market& m, int fixings) {
  validate(o, m);
  if (fixings < 1) throw std::invalid_argument("geometric_asian_price: need one fixing or more");
  // ln G is normal: average of ln S(t_i) with t_i = i T / n.
  const double n = fixings;
  const double t = o.maturity;
  const double mean =
      std::log(m.spot) + (m.rate - m.dividend - 0.5 * m.vol * m.vol) * t * (n + 1.0) / (2.0 * n);
  const double sd = m.vol * std::sqrt(t * (n + 1.0) * (2.0 * n + 1.0) / (6.0 * n * n));
  const double forward = std::exp(mean + 0.5 * sd * sd);
  const double df = std::exp(-m.rate * t);
  if (sd == 0.0) return df * payoff(o.type, forward, o.strike);
  const double d1 = (mean - std::log(o.strike)) / sd + sd;
  const double w = o.type == OptionType::Call ? 1.0 : -1.0;
  return df * w * (forward * math::norm_cdf(w * d1) - o.strike * math::norm_cdf(w * (d1 - sd)));
}

McResult mc_asian(const VanillaOption& o, const Market& m, int fixings, const McConfig& c) {
  check(o, m, c);
  if (fixings < 1) throw std::invalid_argument("mc_asian: need one fixing or more");
  const double dt = o.maturity / fixings;
  const double drift = (m.rate - m.dividend - 0.5 * m.vol * m.vol) * dt;
  const double sd = m.vol * std::sqrt(dt);
  const double df = std::exp(-m.rate * o.maturity);
  math::NormalGenerator normal(c.seed);
  std::vector<double> z(static_cast<std::size_t>(fixings));
  PairStatistics stats;
  for (std::size_t i = 0; i < c.samples; ++i) {
    for (double& v : z) v = normal();
    double y = 0.0, x = 0.0;
    const int mirrors = c.antithetic ? 2 : 1;
    for (int k = 0; k < mirrors; ++k) {
      const double sign = k == 0 ? 1.0 : -1.0;
      double log_s = std::log(m.spot), sum = 0.0, sum_log = 0.0;
      for (const double v : z) {
        log_s += drift + sd * sign * v;
        sum += std::exp(log_s);
        sum_log += log_s;
      }
      y += payoff(o.type, sum / fixings, o.strike);
      x += payoff(o.type, std::exp(sum_log / fixings), o.strike);
    }
    stats.add(df * y / mirrors, df * x / mirrors);
  }
  return c.control_variate ? stats.controlled(geometric_asian_price(o, m, fixings)) : stats.plain();
}

}  // namespace pre
