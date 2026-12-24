// Bridge between the C++ library and the browser. No finance here: each function unpacks numbers,
// calls the library and returns a Float64Array.
#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "pre/aad/greeks.hpp"
#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"
#include "pre/engines/heston.hpp"
#include "pre/engines/monte_carlo.hpp"
#include "pre/engines/pde.hpp"
#include "pre/math/random.hpp"
#include "pre/risk/hedging.hpp"
#include "pre/risk/portfolio.hpp"
#include "pre/vol/svi.hpp"

namespace {

using namespace pre;
using emscripten::val;
using Doubles = std::vector<double>;

val to_js(const Doubles& v) {
  return val::global("Float64Array").new_(val(emscripten::typed_memory_view(v.size(), v.data())));
}
Doubles from_js(const val& v) { return emscripten::convertJSArrayToNumberVector<double>(v); }

VanillaOption option(bool call, bool american, double strike, double maturity) {
  return {call ? OptionType::Call : OptionType::Put,
          american ? Exercise::American : Exercise::European, strike, maturity};
}

std::vector<SviParams> slices(const Doubles& p) {
  std::vector<SviParams> out;
  for (std::size_t i = 0; i + 4 < p.size(); i += 5)
    out.push_back({p[i], p[i + 1], p[i + 2], p[i + 3], p[i + 4]});
  return out;
}

HestonParams heston(const Doubles& p) { return {p.at(0), p.at(1), p.at(2), p.at(3), p.at(4)}; }

/// [price, standard error]. Methods: 0 closed form, 1 tree, 2 PDE, 3 Monte Carlo.
val price(int method, int size, bool call, bool american, double spot, double strike,
          double maturity, double rate, double dividend, double vol) {
  const VanillaOption o = option(call, american, strike, maturity);
  const Market m{spot, rate, dividend, vol};
  if (method == 0) return to_js({black_scholes_price(o, m), 0.0});
  if (method == 1) return to_js({binomial_price(o, m, size), 0.0});
  if (method == 2) return to_js({pde_price(o, m, {size, size}).price, 0.0});
  const McResult r = mc_european(
      o, m,
      {.samples = static_cast<std::size_t>(size), .antithetic = true, .control_variate = true});
  return to_js({r.price, r.std_error});
}

Greeks all_greeks(const VanillaOption& o, const Market& m, int grid) {
  if (o.exercise == Exercise::European) return black_scholes_greeks(o, m);
  const PdeConfig c{grid, grid};
  const PdeResult base = pde_price(o, m, c);
  const auto slope = [&](double Market::*field, double h) {
    Market up = m, down = m;
    up.*field += h;
    down.*field -= h;
    return (pde_price(o, up, c).price - pde_price(o, down, c).price) / (2.0 * h);
  };
  Greeks g;
  g.price = base.price;
  g.delta = base.delta;
  g.gamma = base.gamma;
  g.vega = slope(&Market::vol, 0.005);
  g.rho = slope(&Market::rate, 0.001);
  const double h = std::min(1.0 / 365.0, 0.25 * o.maturity);
  VanillaOption later = o;
  later.maturity -= h;
  g.theta = (pde_price(later, m, c).price - base.price) / h;
  return g;
}

/// For each spot: price, delta, gamma, vega, theta, rho.
val greeks(bool call, bool american, const val& spots, double strike, double maturity, double rate,
           double dividend, double vol, int grid) {
  const VanillaOption o = option(call, american, strike, maturity);
  Doubles out;
  for (const double s : from_js(spots)) {
    const Greeks g = all_greeks(o, {s, rate, dividend, vol}, grid);
    out.insert(out.end(), {g.price, g.delta, g.gamma, g.vega, g.theta, g.rho});
  }
  return to_js(out);
}

/// Vols row by row, one row per maturity.
val svi_vols(const val& params, const val& maturities, const val& log_moneyness) {
  const auto s = slices(from_js(params));
  const Doubles t = from_js(maturities), k = from_js(log_moneyness);
  Doubles out;
  for (std::size_t i = 0; i < s.size(); ++i)
    for (const double x : k) out.push_back(std::sqrt(std::max(s[i].total_variance(x), 0.0) / t[i]));
  return to_js(out);
}

/// Rows of vols, one per maturity in `times`, each with n strikes spread over its own range.
/// Model 0 is the SVI surface (params: 5 per quoted maturity), model 1 is Heston.
val vol_grid(int model, const val& params, const val& maturities, const val& times,
             const val& k_min, const val& k_max, int n) {
  const Doubles p = from_js(params), t = from_js(times), lo = from_js(k_min), hi = from_js(k_max);
  Doubles out;
  const auto fill = [&](std::size_t i, const auto& vol) {
    for (int j = 0; j < n; ++j) out.push_back(vol(lo[i] + (hi[i] - lo[i]) * j / (n - 1)));
  };
  if (model == 0) {
    const VolSurface surface(from_js(maturities), slices(p));
    for (std::size_t i = 0; i < t.size(); ++i)
      fill(i, [&](double k) { return surface.vol(k, t[i]); });
  } else {
    for (std::size_t i = 0; i < t.size(); ++i) {
      const HestonSlice slice(heston(p), t[i]);
      fill(i, [&](double k) { return slice.implied_vol(k); });
    }
  }
  return to_js(out);
}

val butterfly(const val& slice, const val& log_moneyness) {
  const SviParams p = slices(from_js(slice)).at(0);
  Doubles out;
  for (const double x : from_js(log_moneyness)) out.push_back(p.butterfly_g(x));
  return to_js(out);
}

val heston_vols(const val& params, const val& maturities, const val& log_moneyness) {
  const HestonParams p = heston(from_js(params));
  const Doubles k = from_js(log_moneyness);
  Doubles out;
  for (const double t : from_js(maturities)) {
    const HestonSlice slice(p, t);
    for (const double x : k) out.push_back(slice.implied_vol(x));
  }
  return to_js(out);
}

/// [v0, kappa, theta, sigma, rho, rmse] fitted to quotes given as three arrays.
val fit_heston(const val& log_moneyness, const val& maturities, const val& vols) {
  const Doubles k = from_js(log_moneyness), t = from_js(maturities), v = from_js(vols);
  std::vector<VolQuote> quotes;
  for (std::size_t i = 0; i < k.size(); ++i) quotes.push_back({k[i], t[i], v[i], 1.0});
  const HestonFit f = calibrate_heston(quotes);
  return to_js({f.params.v0, f.params.kappa, f.params.theta, f.params.sigma, f.params.rho, f.rmse});
}

/// One simulated life of a sold option. For each date: spot, shares, cash, option value.
val hedge_path(bool call, double spot, double strike, double maturity, double rate, double sold_vol,
               double realized_vol, double drift, double cost, int rebalances, int points,
               double seed) {
  // The price is drawn on a fine grid and read at the hedging dates, so that changing the
  // frequency keeps the same market.
  math::NormalGenerator normal(static_cast<std::uint64_t>(seed));
  const double dt = maturity / points;
  Doubles path{spot};
  double x = std::log(spot);
  const int stride = points / rebalances;
  for (int i = 1; i <= points; ++i) {
    x += (drift - 0.5 * realized_vol * realized_vol) * dt + realized_vol * std::sqrt(dt) * normal();
    if (i % stride == 0) path.push_back(std::exp(x));
  }
  std::vector<risk::HedgeStep> trace;
  (void)risk::hedge_pnl(path, option(call, false, strike, maturity), {spot, rate, 0.0, sold_vol},
                        cost, &trace);
  Doubles out;
  for (const auto& s : trace) out.insert(out.end(), {s.spot, s.shares, s.cash, s.option});
  return to_js(out);
}

/// Final P&L of many independent hedged sales.
val hedge_distribution(bool call, double spot, double strike, double maturity, double rate,
                       double sold_vol, double realized_vol, double drift, double cost,
                       int rebalances, int paths, double seed) {
  math::NormalGenerator normal(static_cast<std::uint64_t>(seed));
  const double dt = maturity / rebalances;
  const double mean = (drift - 0.5 * realized_vol * realized_vol) * dt;
  const double sd = realized_vol * std::sqrt(dt);
  Doubles path(static_cast<std::size_t>(rebalances) + 1, spot), out;
  for (int k = 0; k < paths; ++k) {
    for (std::size_t i = 1; i < path.size(); ++i)
      path[i] = path[i - 1] * std::exp(mean + sd * normal());
    out.push_back(risk::hedge_pnl(path, option(call, false, strike, maturity),
                                  {spot, rate, 0.0, sold_vol}, cost));
  }
  return to_js(out);
}

/// A book on the SVI surface. `book` holds call, american, strike, maturity, quantity per option.
class Book {
 public:
  Book(const val& book, double shares, double spot, double dividend, const val& times,
       const val& rates, const val& maturities, const val& params, int tree_steps)
      : portfolio_(positions(from_js(book)), shares,
                   {spot, dividend, YieldCurve(from_js(times), from_js(rates)),
                    VolSurface(from_js(maturities), slices(from_js(params)))},
                   tree_steps) {}

  /// value, delta, gamma, vega, theta, rho, vanna, volga
  [[nodiscard]] val greeks() const {
    const auto g = portfolio_.greeks();
    return to_js({g.value, g.delta, g.gamma, g.vega, g.theta, g.rho, g.vanna, g.volga});
  }
  /// P&L of each shock, given as spot return, vol shift and days.
  [[nodiscard]] val pnl(const val& shocks) const {
    const Doubles s = from_js(shocks);
    Doubles out;
    for (std::size_t i = 0; i + 2 < s.size(); i += 3)
      out.push_back(portfolio_.pnl({.spot_return = s[i], .vol_shift = s[i + 1], .days = s[i + 2]}));
    return to_js(out);
  }

 private:
  static std::vector<risk::Position> positions(const Doubles& b) {
    std::vector<risk::Position> out;
    for (std::size_t i = 0; i + 4 < b.size(); i += 5)
      out.push_back({option(b[i] != 0.0, b[i + 1] != 0.0, b[i + 2], b[i + 3]), b[i + 4]});
    return out;
  }
  risk::Portfolio portfolio_;
};

aad::TermStructureModel race_model(int periods) {
  aad::TermStructureModel m{100.0, 0.01, {}, {}};
  for (int i = 0; i < periods; ++i) {
    const double x = static_cast<double>(i) / periods;
    m.rates.push_back(0.03 + 0.01 * x);
    m.vols.push_back(0.18 + 0.05 * x);
  }
  return m;
}
val flatten(const aad::AsianSensitivities& a) {
  Doubles out{a.d_spot, a.d_dividend};
  out.insert(out.end(), a.d_rates.begin(), a.d_rates.end());
  out.insert(out.end(), a.d_vols.begin(), a.d_vols.end());
  return to_js(out);
}
const VanillaOption kRaceOption{OptionType::Call, Exercise::European, 100.0, 1.0};
aad::AsianMcConfig race_config(int paths) { return {.paths = static_cast<std::size_t>(paths)}; }

val race_aad(int periods, int paths) {
  return flatten(aad::asian_aad(kRaceOption, race_model(periods), race_config(paths)));
}
val race_bump(int periods, int paths) {
  return flatten(aad::asian_bump(kRaceOption, race_model(periods), race_config(paths)));
}
double race_price(int periods, int paths) {
  return aad::asian_price(kRaceOption, race_model(periods), race_config(paths));
}

}  // namespace

EMSCRIPTEN_BINDINGS(pre) {
  using emscripten::function;
  function("price", &price);
  function("greeks", &greeks);
  function("sviVols", &svi_vols);
  function("volGrid", &vol_grid);
  function("butterfly", &butterfly);
  function("hestonVols", &heston_vols);
  function("fitHeston", &fit_heston);
  function("hedgePath", &hedge_path);
  function("hedgeDistribution", &hedge_distribution);
  function("raceAad", &race_aad);
  function("raceBump", &race_bump);
  function("racePrice", &race_price);
  emscripten::class_<Book>("Book")
      .constructor<const val&, double, double, double, const val&, const val&, const val&,
                   const val&, int>()
      .function("greeks", &Book::greeks)
      .function("pnl", &Book::pnl);
}
