#include <gtest/gtest.h>

#include <cmath>

#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"

namespace {

using namespace pre;

constexpr Market kMarket{100.0, 0.05, 0.0, 0.20};
constexpr VanillaOption kCall{OptionType::Call, Exercise::European, 100.0, 1.0};
constexpr VanillaOption kPut{OptionType::Put, Exercise::European, 100.0, 1.0};

VanillaOption american(VanillaOption o) {
  o.exercise = Exercise::American;
  return o;
}

TEST(BlackScholes, ReferenceValues) {
  EXPECT_NEAR(black_scholes_price(kCall, kMarket), 10.450583572185565, 1e-12);
  EXPECT_NEAR(black_scholes_price(kPut, kMarket), 5.573526022256971, 1e-12);
}

TEST(BlackScholes, ParityBoundsAndMonotonicity) {
  for (const double k : {50.0, 90.0, 100.0, 130.0, 200.0})
    for (const double t : {0.02, 0.5, 3.0})
      for (const double q : {0.0, 0.03}) {
        Market m{100.0, 0.05, q, 0.25};
        const VanillaOption call{OptionType::Call, Exercise::European, k, t};
        const VanillaOption put{OptionType::Put, Exercise::European, k, t};
        const double c = black_scholes_price(call, m), p = black_scholes_price(put, m);
        const double s = 100.0 * std::exp(-q * t), kd = k * std::exp(-0.05 * t);
        EXPECT_NEAR(c - p, s - kd, 1e-11);
        EXPECT_GE(c, std::max(s - kd, 0.0) - 1e-12);
        EXPECT_LE(c, s);
        m.vol = 0.30;
        EXPECT_GE(black_scholes_price(call, m), c);
      }
}

TEST(BlackScholes, DegenerateInputs) {
  Market m = kMarket;
  m.vol = 0.0;
  EXPECT_NEAR(black_scholes_price(kCall, m), 100.0 - 100.0 * std::exp(-0.05), 1e-12);
  VanillaOption expired = kCall;
  expired.maturity = 0.0;
  expired.strike = 90.0;
  EXPECT_DOUBLE_EQ(black_scholes_price(expired, kMarket), 10.0);
  m.spot = -1.0;
  EXPECT_THROW((void)black_scholes_price(kCall, m), std::invalid_argument);
}

TEST(BlackScholes, GreeksMatchFiniteDifferences) {
  const Market m{100.0, 0.04, 0.02, 0.25};
  for (const OptionType type : {OptionType::Call, OptionType::Put}) {
    const VanillaOption o{type, Exercise::European, 110.0, 0.75};
    const Greeks g = black_scholes_greeks(o, m);
    const auto diff = [&](auto bump, double h) {
      Market mu = m, md = m;
      VanillaOption ou = o, od = o;
      bump(mu, ou, h);
      bump(md, od, -h);
      return (black_scholes_price(ou, mu) - black_scholes_price(od, md)) / (2.0 * h);
    };
    EXPECT_NEAR(g.price, black_scholes_price(o, m), 1e-12);
    EXPECT_NEAR(g.delta, diff([](Market& x, VanillaOption&, double h) { x.spot += h; }, 1e-3),
                1e-8);
    EXPECT_NEAR(g.vega, diff([](Market& x, VanillaOption&, double h) { x.vol += h; }, 1e-5), 1e-6);
    EXPECT_NEAR(g.rho, diff([](Market& x, VanillaOption&, double h) { x.rate += h; }, 1e-5), 1e-6);
    EXPECT_NEAR(g.theta, -diff([](Market&, VanillaOption& x, double h) { x.maturity += h; }, 1e-5),
                1e-6);
    Market up = m, down = m;
    up.spot += 0.01;
    down.spot -= 0.01;
    EXPECT_NEAR(g.gamma,
                (black_scholes_greeks(o, up).delta - black_scholes_greeks(o, down).delta) / 0.02,
                1e-8);
  }
}

TEST(Binomial, ConvergesToBlackScholes) {
  const double exact = black_scholes_price(kCall, kMarket);
  EXPECT_NEAR(binomial_price(kCall, kMarket, 1000), exact, 0.0025);
  EXPECT_LT(std::abs(binomial_price(kCall, kMarket, 2000) - exact),
            std::abs(binomial_price(kCall, kMarket, 200) - exact));
}

TEST(Binomial, OneStepMatchesTheHandCalculation) {
  // u = 1.25, d = 0.8, no rate: p = 0.2 / 0.45 and the call is worth 25 p.
  const Market m{100.0, 0.0, 0.0, std::log(1.25)};
  EXPECT_NEAR(binomial_price(kCall, m, 1), 25.0 * 0.2 / 0.45, 1e-12);
}

TEST(Binomial, AmericanExercise) {
  // Without dividends an American call is never exercised early.
  EXPECT_NEAR(binomial_price(american(kCall), kMarket, 500), binomial_price(kCall, kMarket, 500),
              1e-10);
  EXPECT_GT(binomial_price(american(kPut), kMarket, 500), binomial_price(kPut, kMarket, 500) + 0.3);
  // Longstaff and Schwartz (2001), table 1: S = 40, K = 40, vol 20 %, 1 year, r = 6 %. Their put
  // can be exercised 50 times a year, hence the tolerance.
  const VanillaOption ls{OptionType::Put, Exercise::American, 40.0, 1.0};
  EXPECT_NEAR(binomial_price(ls, {40.0, 0.06, 0.0, 0.20}, 2000), 2.314, 0.01);
}

}  // namespace
