#include "pre/engines/pde.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace pre {

PdeResult pde_price(const VanillaOption& o, const Market& m, const PdeConfig& cfg) {
  validate(o, m);
  if (!(m.vol > 0.0 && o.maturity > 0.0))
    throw std::invalid_argument("pde_price: vol and maturity must be positive");
  if (cfg.space_steps < 10 || cfg.time_steps < 3 || !(cfg.width > 0.0))
    throw std::invalid_argument("pde_price: grid too small");

  const auto half = static_cast<std::size_t>((cfg.space_steps + 1) / 2);
  const std::size_t n = 2 * half;  // nodes 0..n, spot at node `half`
  const double span =
      cfg.width * m.vol * std::sqrt(o.maturity) + std::abs(m.rate - m.dividend) * o.maturity;
  const double dx = span / static_cast<double>(half);

  std::vector<double> spot(n + 1), exercise(n + 1), v(n + 1);
  for (std::size_t i = 0; i <= n; ++i) {
    spot[i] = m.spot * std::exp((static_cast<double>(i) - static_cast<double>(half)) * dx);
    exercise[i] = payoff(o.type, spot[i], o.strike);
    // Averaging the payoff over its cell removes the error due to the strike's grid position.
    const double lo = spot[i] * std::exp(-0.5 * dx), hi = spot[i] * std::exp(0.5 * dx);
    if (lo < o.strike && o.strike < hi) {
      const double k = std::log(o.strike / spot[i]);
      v[i] = o.type == OptionType::Call ? (hi - o.strike - o.strike * (0.5 * dx - k)) / dx
                                        : (o.strike * (k + 0.5 * dx) - (o.strike - lo)) / dx;
    } else {
      v[i] = exercise[i];
    }
  }

  // Generator L V = a V[i-1] + b V[i] + c V[i+1].
  const double var = m.vol * m.vol / (dx * dx);
  const double adv = (m.rate - m.dividend - 0.5 * m.vol * m.vol) / (2.0 * dx);
  const double a = 0.5 * var - adv;
  const double b = -var - m.rate;
  const double c = 0.5 * var + adv;

  const bool american = o.exercise == Exercise::American;
  const bool call = o.type == OptionType::Call;
  const auto boundary = [&](std::size_t i, double tau) {
    const double european =
        payoff(o.type, spot[i] * std::exp(-m.dividend * tau), o.strike * std::exp(-m.rate * tau));
    return american ? std::max(european, exercise[i]) : european;
  };

  // One time step solves (I - theta dt L) V_new = (I + (1 - theta) dt L) V_old. The matrix only
  // depends on dt and theta, so its factors are computed once per scheme, not once per step.
  std::vector<double> rhs(n + 1), next(n + 1), weight(n + 1), inverse(n + 1);
  double lo = 0.0, up = 0.0, dt = 0.0, tau = 0.0;
  double ea = 0.0, eb = 0.0, ec = 0.0;
  const auto set_scheme = [&](double new_dt, double theta) {
    dt = new_dt;
    lo = -theta * dt * a;
    up = -theta * dt * c;
    const double di = 1.0 - theta * dt * b;
    const double e = (1.0 - theta) * dt;
    ea = e * a;
    eb = 1.0 + e * b;
    ec = e * c;
    if (call) {
      inverse[1] = 1.0 / di;
      for (std::size_t i = 2; i < n; ++i) {
        weight[i] = lo * inverse[i - 1];
        inverse[i] = 1.0 / (di - weight[i] * up);
      }
    } else {
      inverse[n - 1] = 1.0 / di;
      for (std::size_t i = n - 2; i >= 1; --i) {
        weight[i] = up * inverse[i + 1];
        inverse[i] = 1.0 / (di - weight[i] * lo);
      }
    }
  };
  const auto step = [&] {
    tau += dt;
    for (std::size_t i = 1; i < n; ++i) rhs[i] = ea * v[i - 1] + eb * v[i] + ec * v[i + 1];
    next[0] = boundary(0, tau);
    next[n] = boundary(n, tau);
    rhs[1] -= lo * next[0];
    rhs[n - 1] -= up * next[n];
    // Eliminate from the continuation side, then substitute from the exercise side. For one
    // exercise region (low spots for a put, high spots for a call) taking the maximum during the
    // substitution solves the complementarity problem exactly.
    if (call) {
      for (std::size_t i = 2; i < n; ++i) rhs[i] -= weight[i] * rhs[i - 1];
      double above = 0.0;
      for (std::size_t i = n - 1; i >= 1; --i) {
        above = (rhs[i] - up * above) * inverse[i];
        if (american) above = std::max(above, exercise[i]);
        next[i] = above;
      }
    } else {
      for (std::size_t i = n - 2; i >= 1; --i) rhs[i] -= weight[i] * rhs[i + 1];
      double below = 0.0;
      for (std::size_t i = 1; i < n; ++i) {
        below = (rhs[i] - lo * below) * inverse[i];
        if (american) below = std::max(below, exercise[i]);
        next[i] = below;
      }
    }
    v.swap(next);
  };

  const double full_step = o.maturity / cfg.time_steps;
  set_scheme(0.5 * full_step, 1.0);
  for (int k = 0; k < 4; ++k) step();
  set_scheme(full_step, 0.5);
  for (int k = 2; k < cfg.time_steps; ++k) step();

  const double vx = (v[half + 1] - v[half - 1]) / (2.0 * dx);
  const double vxx = (v[half + 1] - 2.0 * v[half] + v[half - 1]) / (dx * dx);
  return {v[half], vx / m.spot, (vxx - vx) / (m.spot * m.spot)};
}

}  // namespace pre
