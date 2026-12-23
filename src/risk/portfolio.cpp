#include "pre/risk/portfolio.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"

namespace pre::risk {

Portfolio::Portfolio(std::vector<Position> positions, double shares, MarketData market,
                     int tree_steps)
    : positions_(std::move(positions)),
      shares_(shares),
      market_(std::move(market)),
      tree_steps_(tree_steps) {
  vols_.reserve(positions_.size());
  for (const Position& p : positions_) {
    const double t = p.option.maturity;
    const double forward =
        market_.spot * std::exp((market_.curve.zero_rate(t) - market_.dividend) * t);
    vols_.push_back(market_.surface.vol(std::log(p.option.strike / forward), t));
  }
  base_value_ = value();
}

double Portfolio::value(const Shock& shock) const {
  const double spot = market_.spot * (1.0 + shock.spot_return);
  double total = shares_ * spot;
  for (std::size_t i = 0; i < positions_.size(); ++i) {
    VanillaOption o = positions_[i].option;
    Market m;
    m.spot = spot;
    m.dividend = market_.dividend;
    m.rate = market_.curve.zero_rate(o.maturity) + shock.rate_shift;
    m.vol = std::max(vols_[i] * (1.0 + shock.vol_return) + shock.vol_shift, 0.01);
    o.maturity = std::max(o.maturity - shock.days / 365.0, 0.0);
    const double price = o.exercise == Exercise::American ? binomial_price(o, m, tree_steps_)
                                                          : black_scholes_price(o, m);
    total += positions_[i].quantity * price;
  }
  return total;
}

RiskGreeks Portfolio::greeks() const {
  // A tree price is only piecewise smooth in the spot, so gamma needs a bump that spans several
  // nodes: 1 % is a common desk convention.
  constexpr double hs = 0.01, hv = 0.01, hr = 1e-4;
  const double ds = hs * market_.spot;
  RiskGreeks g;
  g.value = base_value_;
  const double up = value({.spot_return = hs}), down = value({.spot_return = -hs});
  g.delta = (up - down) / (2.0 * ds);
  g.gamma = (up - 2.0 * base_value_ + down) / (ds * ds);
  g.vega = 0.5 * (value({.vol_shift = hv}) - value({.vol_shift = -hv}));
  g.relative_vega = 0.5 * (value({.vol_return = hv}) - value({.vol_return = -hv}));
  // Second derivatives use a wider vol bump, for the same reason as gamma.
  constexpr double hw = 0.05;
  const auto both = [&](double s, double v) { return value({.spot_return = s, .vol_return = v}); };
  g.vanna =
      (both(hs, hw) - both(hs, -hw) - both(-hs, hw) + both(-hs, -hw)) / (4.0 * ds * hw * 100.0);
  g.volga = (both(0.0, hw) - 2.0 * base_value_ + both(0.0, -hw)) / (hw * hw * 1e4);
  g.rho = 0.5 * (value({.rate_shift = hr}) - value({.rate_shift = -hr}));
  g.theta = value({.days = 1.0}) - base_value_;
  return g;
}

double Portfolio::explain(const RiskGreeks& g, double spot, const Shock& s, bool cross_terms) {
  const double ds = spot * s.spot_return;
  const double dv = 100.0 * s.vol_return;
  double pnl = g.delta * ds + 0.5 * g.gamma * ds * ds + g.vega * s.vol_shift * 100.0 +
               g.relative_vega * dv + g.rho * s.rate_shift * 1e4 + g.theta * s.days;
  if (cross_terms) pnl += g.vanna * ds * dv + 0.5 * g.volga * dv * dv;
  return pnl;
}

}  // namespace pre::risk
