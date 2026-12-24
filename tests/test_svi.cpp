#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "pre/engines/black_scholes.hpp"
#include "pre/vol/svi.hpp"

namespace {

using namespace pre;

TEST(Svi, RecoversAKnownSlice) {
  const SviParams truth{0.01, 0.12, -0.6, 0.03, 0.15};
  constexpr double t = 0.5;
  std::vector<double> k, vol;
  for (int i = -15; i <= 10; ++i) {
    k.push_back(0.03 * i);
    vol.push_back(std::sqrt(truth.total_variance(k.back()) / t));
  }
  const SviFit fit = calibrate_svi(k, vol, t);
  EXPECT_TRUE(fit.converged);
  EXPECT_LT(fit.rmse, 1e-6);
  EXPECT_NEAR(fit.params.rho, truth.rho, 1e-2);
}

TEST(Svi, SteepSkewKeepsAdmissibleWings) {
  // Nearly straight smile with a slight turn at the right edge, like two-week SPY options. Without
  // a bound on the wings the least-squares optimum lies at b = infinity, rho = 1.
  std::vector<double> k, vol;
  for (int i = 0; i <= 60; ++i) {
    k.push_back(-0.12 + 0.165 * i / 60.0);
    vol.push_back(0.105 - 1.25 * k.back() + 0.045 * std::exp(k.back() / 0.02) / 5.0);
  }
  const SviFit fit = calibrate_svi(k, vol, 0.044);
  const SviParams& p = fit.params;
  EXPECT_LE(p.b * (1.0 + std::abs(p.rho)), 2.0);  // Lee's moment formula
  EXPECT_GT(p.total_variance(0.3), 0.0);
  EXPECT_LT(p.total_variance(0.3), 2.0);
  EXPECT_LT(fit.rmse, 0.01);
}

TEST(Svi, ButterflyTestMatchesTheDensityOfPrices) {
  // Axel Vogt's example (Gatheral and Jacquier, 2014): a smile that looks fine but is not.
  const SviParams vogt{-0.0410, 0.1331, 0.3060, 0.3586, 0.4153};
  // Independent check: g has the sign of the second derivative of call prices in strike.
  const auto call = [&](double strike) {
    const Market m{1.0, 0.0, 0.0, std::sqrt(vogt.total_variance(std::log(strike)))};
    return black_scholes_price({OptionType::Call, Exercise::European, strike, 1.0}, m);
  };
  bool seen_negative = false;
  for (const double k : {-1.0, -0.5, 0.0, 0.4, 0.8, 1.0, 1.2}) {
    const double strike = std::exp(k), h = 1e-3 * strike;
    const double convexity = call(strike + h) - 2.0 * call(strike) + call(strike - h);
    EXPECT_EQ(vogt.butterfly_g(k) > 0.0, convexity > 0.0) << k;
    seen_negative = seen_negative || convexity < 0.0;
  }
  EXPECT_TRUE(seen_negative);
}

TEST(VolSurface, InterpolatesTotalVarianceAndDetectsArbitrage) {
  const SviParams near{0.005, 0.05, -0.5, 0.0, 0.1}, far{0.02, 0.06, -0.5, 0.0, 0.1};
  const VolSurface s({0.25, 1.0}, {near, far});
  EXPECT_NEAR(s.vol(0.1, 1.0), std::sqrt(far.total_variance(0.1)), 1e-15);
  const double w = 0.5 * (near.total_variance(0.0) + far.total_variance(0.0));
  EXPECT_NEAR(s.vol(0.0, 0.625), std::sqrt(w / 0.625), 1e-15);
  EXPECT_GT(s.min_calendar(-0.5, 0.5), 0.0);
  EXPECT_GT(s.min_butterfly(-0.5, 0.5), 0.0);
  EXPECT_LT(VolSurface({0.25, 1.0}, {far, near}).min_calendar(-0.5, 0.5), 0.0);
  EXPECT_DOUBLE_EQ(VolSurface(0.3).vol(0.7, 4.0), 0.3);
}

}  // namespace
