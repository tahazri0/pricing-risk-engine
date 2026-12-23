#pragma once

#include <vector>

#include "pre/instruments/option.hpp"
#include "pre/market/yield_curve.hpp"
#include "pre/vol/svi.hpp"

namespace pre::risk {

struct MarketData {
  double spot = 0.0;
  double dividend = 0.0;
  YieldCurve curve{0.0};
  VolSurface surface{0.2};
};

/// A move of the market. The default value is "nothing happens".
struct Shock {
  double spot_return = 0.0;  ///< relative: -0.10 is a 10 % fall
  double vol_shift = 0.0;    ///< absolute: +0.01 is one vol point
  double vol_return = 0.0;   ///< relative: +0.50 multiplies vols by 1.5
  double rate_shift = 0.0;   ///< absolute, parallel
  double days = 0.0;         ///< calendar days elapsed
};

struct Position {
  VanillaOption option;
  double quantity = 0.0;  ///< units of the underlying covered: contracts x multiplier, signed
};

struct RiskGreeks {
  double value = 0.0;
  double delta = 0.0;          ///< per 1.00 of spot
  double gamma = 0.0;          ///< per 1.00 of spot, squared
  double vega = 0.0;           ///< per vol point, all vols moving by the same amount
  double relative_vega = 0.0;  ///< per 1 % proportional move of all vols
  double vanna = 0.0;          ///< change of delta per 1 % proportional move of all vols
  double volga = 0.0;          ///< change of relative_vega per 1 % proportional move of all vols
  double theta = 0.0;          ///< per calendar day
  double rho = 0.0;            ///< per basis point
};

/// Options and shares on one underlying. Each option keeps the vol read on the surface today
/// when the spot moves ("sticky strike"); vol shocks are applied on top.
class Portfolio {
 public:
  Portfolio(std::vector<Position> positions, double shares, MarketData market,
            int tree_steps = 400);

  [[nodiscard]] double value(const Shock& shock = {}) const;
  [[nodiscard]] double pnl(const Shock& shock) const { return value(shock) - base_value_; }

  /// Bump-and-revalue: central differences for spot, vol and rate, one day forward for theta.
  [[nodiscard]] RiskGreeks greeks() const;

  /// Taylor estimate of the P&L from the greeks alone. With `cross_terms`, the second-order
  /// effects of proportional vol moves (vanna and volga) are included.
  [[nodiscard]] static double explain(const RiskGreeks& g, double spot, const Shock& shock,
                                      bool cross_terms = true);

  [[nodiscard]] double spot() const noexcept { return market_.spot; }

 private:
  std::vector<Position> positions_;
  std::vector<double> vols_;
  double shares_;
  MarketData market_;
  int tree_steps_;
  double base_value_ = 0.0;
};

}  // namespace pre::risk
