#include <gtest/gtest.h>

#include <cmath>
#include <numeric>
#include <vector>

#include "pre/engines/black_scholes.hpp"
#include "pre/risk/portfolio.hpp"
#include "pre/risk/var.hpp"

namespace {

using namespace pre;
using namespace pre::risk;

const MarketData kData{100.0, 0.01, YieldCurve(0.04), VolSurface(0.25)};
const VanillaOption kCall{OptionType::Call, Exercise::European, 105.0, 0.5};

TEST(Portfolio, ValueIsLinearInPositions) {
  const double call = black_scholes_price(kCall, {100.0, 0.04, 0.01, 0.25});
  const Portfolio p({{kCall, 10.0}, {kCall, -4.0}}, 7.0, kData);
  EXPECT_NEAR(p.value(), 6.0 * call + 700.0, 1e-10);
  EXPECT_DOUBLE_EQ(p.pnl({}), 0.0);
}

TEST(Portfolio, BumpGreeksMatchClosedForms) {
  const Portfolio p({{kCall, 1.0}}, 0.0, kData);
  const Greeks exact = black_scholes_greeks(kCall, {100.0, 0.04, 0.01, 0.25});
  const RiskGreeks g = p.greeks();
  EXPECT_NEAR(g.delta, exact.delta, 1e-4);
  EXPECT_NEAR(g.gamma, exact.gamma, 1e-4);
  EXPECT_NEAR(g.vega, exact.vega / 100.0, 1e-4);
  EXPECT_NEAR(g.relative_vega, 0.25 * g.vega, 1e-4);
  EXPECT_NEAR(g.rho, exact.rho / 1e4, 1e-7);
  EXPECT_NEAR(g.theta, exact.theta / 365.0, 1e-4);
}

TEST(Portfolio, TaylorExplainsSmallMovesButNotCrashes) {
  const Portfolio p({{kCall, -100.0}}, 45.0, kData);
  const RiskGreeks g = p.greeks();
  const Shock small{.spot_return = 0.005, .vol_shift = 0.002, .days = 1.0};
  EXPECT_NEAR(Portfolio::explain(g, 100.0, small), p.pnl(small), 0.01 * std::abs(p.pnl(small)));
  const Shock crash{.spot_return = -0.25, .vol_shift = 0.2};
  EXPECT_GT(std::abs(Portfolio::explain(g, 100.0, crash) - p.pnl(crash)),
            0.2 * std::abs(p.pnl(crash)));
}

TEST(Portfolio, CrossTermsMatchClosedFormsAndImproveTheExplanation) {
  // Out-of-the-money option, where vanna and volga are far from zero.
  const VanillaOption o{OptionType::Put, Exercise::European, 80.0, 0.5};
  const Portfolio p({{o, 1.0}}, 0.0, kData);
  const RiskGreeks g = p.greeks();
  const Market m{100.0, 0.04, 0.01, 0.25};
  const double sd = 0.25 * std::sqrt(0.5);
  const double d1 = (std::log(100.0 / 80.0) + 0.03 * 0.5) / sd + 0.5 * sd, d2 = d1 - sd;
  const double vega = black_scholes_greeks(o, m).vega;
  EXPECT_NEAR(g.vanna, -vega * d2 / (100.0 * sd) * 0.0025, 1e-5);
  EXPECT_NEAR(g.volga, vega * d1 * d2 / 0.25 * 0.0025 * 0.0025, 1e-5);
  const Shock s{.spot_return = -0.02, .vol_return = 0.15};
  EXPECT_LT(std::abs(Portfolio::explain(g, 100.0, s) - p.pnl(s)),
            0.2 * std::abs(Portfolio::explain(g, 100.0, s, false) - p.pnl(s)));
}

TEST(Var, KnownSample) {
  std::vector<double> pnl(500);  // -250, ..., 249
  std::iota(pnl.begin(), pnl.end(), -250.0);
  EXPECT_DOUBLE_EQ(value_at_risk(pnl, 0.99), 246.0);  // fifth worst
  // 2.5 % of 500 is 12.5: twelve worst losses and half of the thirteenth.
  EXPECT_NEAR(expected_shortfall(pnl, 0.975), (12.0 * 244.5 + 0.5 * 238.0) / 12.5, 1e-9);
  EXPECT_GE(expected_shortfall(pnl, 0.99), value_at_risk(pnl, 0.99));
  EXPECT_THROW((void)value_at_risk({}, 0.99), std::invalid_argument);
}

}  // namespace
