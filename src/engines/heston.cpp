#include "pre/engines/heston.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "pre/engines/black_scholes.hpp"
#include "pre/engines/pair_statistics.hpp"
#include "pre/math/linear_algebra.hpp"
#include "pre/math/parallel.hpp"
#include "pre/vol/implied_vol.hpp"

namespace pre {
namespace {

using Complex = std::complex<double>;

void check(const HestonParams& p) {
  if (!(p.v0 > 0.0 && p.kappa > 0.0 && p.theta > 0.0 && p.sigma > 0.0 && std::abs(p.rho) < 1.0))
    throw std::invalid_argument("Heston: parameters must be positive, with |rho| < 1");
}

/// E[exp(i z ln(S_T / F))]. This arrangement of the formula keeps the complex logarithm on its
/// principal branch (Albrecher et al., "The little Heston trap", 2007).
Complex characteristic(const HestonParams& p, double t, Complex z) {
  const Complex i(0.0, 1.0);
  const double s2 = p.sigma * p.sigma;
  const Complex b = p.kappa - p.rho * p.sigma * i * z;
  const Complex d = std::sqrt(b * b + s2 * (i * z + z * z));
  const Complex g = (b - d) / (b + d);
  const Complex e = std::exp(-d * t);
  const Complex c =
      p.kappa * p.theta / s2 * ((b - d) * t - 2.0 * std::log((1.0 - g * e) / (1.0 - g)));
  return std::exp(c + p.v0 * (b - d) / s2 * (1.0 - e) / (1.0 - g * e));
}

// Positive nodes and weights of the 16-point Gauss-Legendre rule on [-1, 1].
constexpr std::array<double, 8> kNodes{0.0950125098376374, 0.2816035507792589, 0.4580167776572274,
                                       0.6178762444026438, 0.7554044083550030, 0.8656312023878318,
                                       0.9445750230732326, 0.9894009349916499};
constexpr std::array<double, 8> kWeights{0.1894506104550685, 0.1826034150449236, 0.1691565193950025,
                                         0.1495959888165767, 0.1246289712555339, 0.0951585116824928,
                                         0.0622535239386479, 0.0271524594117541};

Market forward_market(double vol) { return {1.0, 0.0, 0.0, vol}; }

}  // namespace

double HestonParams::expected_variance(double t) const noexcept {
  return theta * t - (v0 - theta) * std::expm1(-kappa * t) / kappa;
}

HestonSlice::HestonSlice(const HestonParams& p, double maturity)
    : maturity_(maturity), control_variance_(p.expected_variance(maturity)) {
  check(p);
  if (!(maturity > 0.0)) throw std::invalid_argument("Heston: maturity must be positive");
  // Lewis (2001): call = 1 - sqrt(K) / pi * integral of Re[exp(-iuk) phi(u - i/2)] / (u^2 + 1/4).
  // The same formula with a Black-Scholes phi is known exactly, so only the difference between the
  // two is integrated: it is small, and vanishes at u = 0.
  const auto integrand = [&](double u) {
    const double q = u * u + 0.25;
    return (characteristic(p, maturity, {u, -0.5}) - std::exp(-0.5 * control_variance_ * q)) / q;
  };
  double upper = 8.0;
  while (upper < 1e6 &&
         (std::abs(integrand(upper)) > 1e-13 || std::abs(integrand(0.8 * upper)) > 1e-12))
    upper *= 1.5;
  // Panels grow geometrically from u = 0, where the integrand varies fastest.
  constexpr int panels = 24;
  nodes_.reserve(panels * 16);
  values_.reserve(panels * 16);
  double lo = 0.0;
  for (int k = 1; k <= panels; ++k) {
    const double x = static_cast<double>(k) / panels;
    const double hi = upper * x * x;
    const double half = 0.5 * (hi - lo), mid = 0.5 * (hi + lo);
    for (std::size_t j = 0; j < kNodes.size(); ++j)
      for (const double sign : {-1.0, 1.0}) {
        const double u = mid + sign * half * kNodes[j];
        nodes_.push_back(u);
        values_.push_back(half * kWeights[j] * integrand(u));
      }
    lo = hi;
  }
}

double HestonSlice::call(double k) const {
  double sum = 0.0;
  for (std::size_t j = 0; j < nodes_.size(); ++j) {
    const double a = nodes_[j] * k;
    sum += values_[j].real() * std::cos(a) + values_[j].imag() * std::sin(a);
  }
  const double strike = std::exp(k);
  const double control =
      black_scholes_price({OptionType::Call, Exercise::European, strike, maturity_},
                          forward_market(std::sqrt(control_variance_ / maturity_)));
  const double price = control - std::sqrt(strike) * std::numbers::inv_pi * sum;
  return std::clamp(price, std::max(1.0 - strike, 0.0), 1.0);
}

double HestonSlice::implied_vol(double k) const {
  // Out-of-the-money side: an in-the-money price is mostly intrinsic value.
  const double strike = std::exp(k);
  const bool use_put = k < 0.0;
  const double price = use_put ? call(k) - 1.0 + strike : call(k);
  const VanillaOption o{use_put ? OptionType::Put : OptionType::Call, Exercise::European, strike,
                        maturity_};
  return pre::implied_vol(price, o, forward_market(0.0))
      .value_or(std::numeric_limits<double>::quiet_NaN());
}

double heston_price(const VanillaOption& o, const Market& m, const HestonParams& p) {
  validate(o, m);
  if (o.exercise != Exercise::European)
    throw std::invalid_argument("heston_price: European exercise only");
  const double df = std::exp(-m.rate * o.maturity);
  const double forward = m.spot * std::exp((m.rate - m.dividend) * o.maturity);
  const double call = forward * HestonSlice(p, o.maturity).call(std::log(o.strike / forward));
  return df * (o.type == OptionType::Call ? call : call - forward + o.strike);
}

McResult mc_heston(const VanillaOption& o, const Market& m, const HestonParams& p, int steps,
                   const McConfig& c) {
  validate(o, m);
  check(p);
  if (o.exercise != Exercise::European || !(o.maturity > 0.0) || steps < 1 || c.samples < 3)
    throw std::invalid_argument("mc_heston: invalid arguments");
  const double dt = o.maturity / steps;
  const double decay = std::exp(-p.kappa * dt);
  const double s2 = p.sigma * p.sigma;
  // Conditional mean and variance of v(t + dt) are linear in v(t).
  const double var_v = s2 * decay * (1.0 - decay) / p.kappa;
  const double var_0 = p.theta * s2 * (1.0 - decay) * (1.0 - decay) / (2.0 * p.kappa);
  const double k0 = (m.rate - m.dividend - p.rho * p.kappa * p.theta / p.sigma) * dt;
  const double common = 0.5 * dt * (p.kappa * p.rho / p.sigma - 0.5);
  const double k1 = common - p.rho / p.sigma;
  const double k2 = common + p.rho / p.sigma;
  const double k3 = 0.5 * dt * (1.0 - p.rho * p.rho);
  const double df = std::exp(-m.rate * o.maturity);

  const auto path = [&](std::span<const double> z, double sign) {
    double log_s = std::log(m.spot), v = p.v0;
    for (std::size_t i = 0; i < z.size(); i += 2) {
      const double mean = p.theta + (v - p.theta) * decay;
      const double psi = (var_v * v + var_0) / (mean * mean);
      const double zv = sign * z[i];
      double next = 0.0;
      if (psi <= 1.5) {  // squared normal
        const double t = 2.0 / psi;
        const double b2 = t - 1.0 + std::sqrt(t * (t - 1.0));
        const double x = std::sqrt(b2) + zv;
        next = mean / (1.0 + b2) * x * x;
      } else {  // mass at zero with an exponential tail
        const double at_zero = (psi - 1.0) / (psi + 1.0);
        const double survival = math::norm_cdf(-zv);
        if (survival < 1.0 - at_zero)
          next = std::log((1.0 - at_zero) / survival) * mean / (1.0 - at_zero);
      }
      log_s += k0 + k1 * v + k2 * next + std::sqrt(k3 * (v + next)) * sign * z[i + 1];
      v = next;
    }
    return std::exp(log_s);
  };
  const auto simulate = [&](math::NormalGenerator& normal, std::size_t n) {
    std::vector<double> z(2 * static_cast<std::size_t>(steps));
    PairStatistics stats;
    for (std::size_t i = 0; i < n; ++i) {
      for (double& x : z) x = normal();
      double spot = path(z, 1.0);
      double y = payoff(o.type, spot, o.strike);
      if (c.antithetic) {
        const double mirror = path(z, -1.0);
        y = 0.5 * (y + payoff(o.type, mirror, o.strike));
        spot = 0.5 * (spot + mirror);
      }
      stats.add(df * y, df * spot);
    }
    return stats;
  };
  const PairStatistics stats = math::simulate_blocks(c.samples, c.seed, c.threads, simulate);
  return c.control_variate ? stats.controlled(m.spot * std::exp(-m.dividend * o.maturity))
                           : stats.plain();
}

HestonFit calibrate_heston(std::span<const VolQuote> quotes) {
  if (quotes.size() < 5) throw std::invalid_argument("calibrate_heston: need at least 5 quotes");
  // Residual = price error / vega, which is the vol error to first order and needs no inversion.
  struct Target {
    double price, scale;
  };
  std::vector<Target> targets;
  for (const VolQuote& q : quotes) {
    if (!(q.maturity > 0.0 && q.vol > 0.0 && q.weight >= 0.0))
      throw std::invalid_argument("calibrate_heston: invalid quote");
    const Greeks g = black_scholes_greeks(
        {OptionType::Call, Exercise::European, std::exp(q.log_moneyness), q.maturity},
        forward_market(q.vol));
    targets.push_back({g.price, std::sqrt(q.weight) / std::max(g.vega, 1e-6)});
  }
  const auto decode = [](const std::vector<double>& x) {
    return HestonParams{std::exp(x[0]), std::exp(x[1]), std::exp(x[2]), std::exp(x[3]),
                        std::tanh(x[4])};
  };
  const auto for_each_quote = [&](const HestonParams& p, const auto& visit) {
    for (std::size_t i = 0; i < quotes.size();) {
      const double t = quotes[i].maturity;
      const HestonSlice slice(p, t);
      for (; i < quotes.size() && quotes[i].maturity == t; ++i) visit(i, slice);
    }
  };
  const auto residuals = [&](const std::vector<double>& x) {
    std::vector<double> r(quotes.size(), std::numeric_limits<double>::infinity());
    // Outside this box the step is refused: the cost becomes infinite.
    for (const double v : x)
      if (!(std::abs(v) < 7.0)) return r;
    for_each_quote(decode(x), [&](std::size_t i, const HestonSlice& slice) {
      r[i] = (slice.call(quotes[i].log_moneyness) - targets[i].price) * targets[i].scale;
    });
    return r;
  };

  const auto nearest =
      std::min_element(quotes.begin(), quotes.end(), [](const auto& a, const auto& b) {
        return std::abs(a.log_moneyness) < std::abs(b.log_moneyness);
      });
  const double v = std::log(nearest->vol * nearest->vol);
  math::LeastSquaresResult best;
  best.cost = std::numeric_limits<double>::infinity();
  for (const double kappa : {1.0, 5.0})
    for (const double sigma : {0.5, 1.5}) {
      auto fit = math::levenberg_marquardt(
          residuals, {v, std::log(kappa), v, std::log(sigma), std::atanh(-0.6)}, 100, 1e-10);
      if (fit.cost < best.cost) best = std::move(fit);
    }

  HestonFit out{decode(best.x), 0.0, best.iterations, best.converged};
  double sum = 0.0;
  for_each_quote(out.params, [&](std::size_t i, const HestonSlice& slice) {
    const double e = slice.implied_vol(quotes[i].log_moneyness) - quotes[i].vol;
    sum += e * e;
  });
  out.rmse = std::sqrt(sum / static_cast<double>(quotes.size()));
  return out;
}

}  // namespace pre
