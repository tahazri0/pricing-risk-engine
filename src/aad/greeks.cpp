#include "pre/aad/greeks.hpp"

#include <cmath>
#include <stdexcept>

#include "pre/aad/number.hpp"
#include "pre/engines/black_scholes.hpp"
#include "pre/math/random.hpp"

namespace pre::aad {
namespace {

double positive_part(double x) { return x > 0.0 ? x : 0.0; }

/// Quantities shared by all paths.
template <class T>
struct Setup {
  T log_spot;
  T discount;
  std::vector<T> drift;
  std::vector<T> sd;
};

template <class T>
Setup<T> prepare(const T& spot, const T& dividend, const std::vector<T>& rates,
                 const std::vector<T>& vols, double dt) {
  using std::exp;
  using std::log;
  Setup<T> s;
  s.log_spot = log(spot);
  T integral = rates[0] * dt;
  for (std::size_t i = 1; i < rates.size(); ++i) integral += rates[i] * dt;
  s.discount = exp(-integral);
  s.drift.reserve(rates.size());
  s.sd.reserve(rates.size());
  for (std::size_t i = 0; i < rates.size(); ++i) {
    s.drift.push_back((rates[i] - dividend - 0.5 * vols[i] * vols[i]) * dt);
    s.sd.push_back(vols[i] * std::sqrt(dt));
  }
  return s;
}

/// Discounted payoff of one path: the same code for T = double and T = Number.
template <class T>
T simulate(OptionType type, double strike, const Setup<T>& s, const double* z) {
  using std::exp;
  T log_s = s.log_spot + s.drift[0] + s.sd[0] * z[0];
  T sum = exp(log_s);
  for (std::size_t i = 1; i < s.sd.size(); ++i) {
    log_s += s.drift[i] + s.sd[i] * z[i];
    sum += exp(log_s);
  }
  const T average = sum / static_cast<double>(s.sd.size());
  return s.discount * positive_part(type == OptionType::Call ? average - strike : strike - average);
}

double check(const VanillaOption& o, const TermStructureModel& m, const AsianMcConfig& c) {
  validate(o, {m.spot, 0.0, m.dividend, 0.0});
  if (m.rates.empty() || m.rates.size() != m.vols.size())
    throw std::invalid_argument("asian: one rate and one vol per period are needed");
  if (!(o.maturity > 0.0) || c.paths < 2)
    throw std::invalid_argument("asian: need a positive maturity and at least 2 paths");
  return o.maturity / static_cast<double>(m.rates.size());
}

/// One row of normal draws per path.
std::vector<double> make_draws(std::size_t periods, const AsianMcConfig& c) {
  math::NormalGenerator normal(c.seed);
  std::vector<double> z(periods * c.paths);
  for (double& v : z) v = normal();
  return z;
}

double price_on(const VanillaOption& o, const TermStructureModel& m, double dt,
                const std::vector<double>& draws) {
  const auto setup = prepare<double>(m.spot, m.dividend, m.rates, m.vols, dt);
  const std::size_t periods = m.rates.size();
  double sum = 0.0;
  for (std::size_t i = 0; i < draws.size(); i += periods)
    sum += simulate(o.type, o.strike, setup, &draws[i]);
  return sum * static_cast<double>(periods) / static_cast<double>(draws.size());
}

}  // namespace

BsSensitivities black_scholes(const VanillaOption& o, const Market& m) {
  validate(o, m);
  Tape& tape = Tape::active();
  tape.clear();
  const Number spot(m.spot), maturity(o.maturity), rate(m.rate), dividend(m.dividend), vol(m.vol);
  const Number price = black_scholes_formula(o.type, spot, o.strike, maturity, rate, dividend, vol);
  tape.propagate(price.index(), 1.0);
  return {price.value(),  spot.adjoint(),     vol.adjoint(),
          rate.adjoint(), dividend.adjoint(), -maturity.adjoint()};
}

double asian_price(const VanillaOption& o, const TermStructureModel& m, const AsianMcConfig& c) {
  const double dt = check(o, m, c);
  return price_on(o, m, dt, make_draws(m.rates.size(), c));
}

AsianSensitivities asian_aad(const VanillaOption& o, const TermStructureModel& m,
                             const AsianMcConfig& c) {
  const double dt = check(o, m, c);
  Tape& tape = Tape::active();
  tape.clear();
  const Number spot(m.spot), dividend(m.dividend);
  const std::vector<Number> rates(m.rates.begin(), m.rates.end());
  const std::vector<Number> vols(m.vols.begin(), m.vols.end());
  const auto setup = prepare<Number>(spot, dividend, rates, vols, dt);
  const std::size_t mark = tape.size();

  math::NormalGenerator normal(c.seed);
  std::vector<double> z(m.rates.size());
  const double n = static_cast<double>(c.paths);
  double sum = 0.0, sum2 = 0.0;
  for (std::size_t p = 0; p < c.paths; ++p) {
    for (double& v : z) v = normal();
    const Number y = simulate(o.type, o.strike, setup, z.data());
    sum += y.value();
    sum2 += y.value() * y.value();
    tape.propagate(y.index(), 1.0 / n, mark);  // this path only, down to the set-up section
    tape.rewind(mark);
  }
  tape.propagate_from(mark);  // the set-up section, once for all paths

  AsianSensitivities out;
  out.price = sum / n;
  out.std_error = std::sqrt((sum2 / n - out.price * out.price) / (n - 1.0));
  out.d_spot = spot.adjoint();
  out.d_dividend = dividend.adjoint();
  for (const Number& r : rates) out.d_rates.push_back(r.adjoint());
  for (const Number& v : vols) out.d_vols.push_back(v.adjoint());
  return out;
}

AsianSensitivities asian_bump(const VanillaOption& o, const TermStructureModel& m,
                              const AsianMcConfig& c, double bump) {
  const double dt = check(o, m, c);
  const std::vector<double> draws = make_draws(m.rates.size(), c);
  TermStructureModel work = m;
  const auto derivative = [&](double& input, double h) {
    const double x = input;
    input = x + h;
    const double up = price_on(o, work, dt, draws);
    input = x - h;
    const double down = price_on(o, work, dt, draws);
    input = x;
    return (up - down) / (2.0 * h);
  };
  AsianSensitivities out;
  out.price = price_on(o, m, dt, draws);
  out.d_spot = derivative(work.spot, bump * m.spot);
  out.d_dividend = derivative(work.dividend, bump);
  for (double& r : work.rates) out.d_rates.push_back(derivative(r, bump));
  for (double& v : work.vols) out.d_vols.push_back(derivative(v, bump));
  return out;
}

}  // namespace pre::aad
