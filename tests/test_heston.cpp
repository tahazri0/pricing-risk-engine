#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "pre/engines/black_scholes.hpp"
#include "pre/engines/heston.hpp"

namespace {

using namespace pre;

const Market kMarket{100.0, 0.03, 0.01, 0.0};
const HestonParams kParams{0.04, 1.5, 0.05, 0.6, -0.7};

TEST(Heston, BecomesBlackScholesWithoutVolOfVol) {
  const HestonParams flat{0.04, 1.0, 0.04, 1e-4, 0.0};
  Market m = kMarket;
  m.vol = 0.2;
  for (const OptionType type : {OptionType::Call, OptionType::Put})
    for (const double k : {70.0, 100.0, 140.0}) {
      const VanillaOption o{type, Exercise::European, k, 0.7};
      EXPECT_NEAR(heston_price(o, kMarket, flat), black_scholes_price(o, m), 1e-6);
    }
}

TEST(Heston, SimulationAgreesWithTheFormula) {
  // The second set breaks the Feller condition, the hard case for simulation.
  for (const HestonParams& p : {kParams, HestonParams{0.02, 3.0, 0.04, 1.2, -0.8}})
    for (const double k : {85.0, 100.0, 115.0}) {
      const VanillaOption o{OptionType::Call, Exercise::European, k, 1.0};
      const McResult r =
          mc_heston(o, kMarket, p, 50,
                    {.samples = 60'000, .antithetic = true, .control_variate = true, .threads = 2});
      EXPECT_NEAR(r.price, heston_price(o, kMarket, p), 4.0 * r.std_error + 0.01) << k;
    }
}

TEST(Heston, NegativeCorrelationTiltsTheSmile) {
  const HestonSlice s(kParams, 0.5);
  EXPECT_GT(s.implied_vol(-0.2), s.implied_vol(0.0));
  EXPECT_GT(s.implied_vol(0.0), s.implied_vol(0.1));
  HestonParams symmetric = kParams;
  symmetric.rho = 0.0;
  const HestonSlice t(symmetric, 0.5);
  EXPECT_NEAR(t.implied_vol(-0.2), t.implied_vol(0.2), 1e-9);
}

TEST(Heston, CalibrationRecoversKnownParameters) {
  std::vector<VolQuote> quotes;
  for (const double t : {0.1, 0.5, 1.5}) {
    const HestonSlice s(kParams, t);
    for (int i = -4; i <= 3; ++i) {
      const double k = 0.1 * i * std::sqrt(t);
      quotes.push_back({k, t, s.implied_vol(k), 1.0});
    }
  }
  const HestonFit fit = calibrate_heston(quotes);
  EXPECT_LT(fit.rmse, 1e-6);
  EXPECT_NEAR(fit.params.v0, kParams.v0, 1e-5);
  EXPECT_NEAR(fit.params.kappa, kParams.kappa, 1e-2);
  EXPECT_NEAR(fit.params.theta, kParams.theta, 1e-4);
  EXPECT_NEAR(fit.params.sigma, kParams.sigma, 1e-3);
  EXPECT_NEAR(fit.params.rho, kParams.rho, 1e-3);
}

TEST(Heston, RejectsBadParameters) {
  const VanillaOption o{OptionType::Call, Exercise::European, 100.0, 1.0};
  EXPECT_THROW((void)heston_price(o, kMarket, {0.04, 1.0, 0.04, 0.5, -1.0}), std::invalid_argument);
}

}  // namespace
