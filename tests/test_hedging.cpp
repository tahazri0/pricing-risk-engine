#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "pre/engines/black_scholes.hpp"
#include "pre/risk/hedging.hpp"

namespace {

using namespace pre;
using namespace pre::risk;

constexpr Market kMarket{100.0, 0.05, 0.0, 0.20};
constexpr VanillaOption kCall{OptionType::Call, Exercise::European, 100.0, 1.0};

TEST(Hedging, HandCalculationFromTheManual) {
  EXPECT_NEAR(hedge_pnl(std::vector{100.0, 110.0, 105.0}, kCall, kMarket), 4.467178764797765,
              1e-10);
}

TEST(Hedging, TraceShowsThePositionAtEachDate) {
  std::vector<HedgeStep> trace;
  const double pnl = hedge_pnl(std::vector{100.0, 110.0, 105.0}, kCall, kMarket, 0.0, &trace);
  ASSERT_EQ(trace.size(), 3U);
  EXPECT_NEAR(trace[0].pnl(), 0.0, 1e-12);  // sold and hedged at the model price
  EXPECT_NEAR(trace[1].cash, -74.90332893540281, 1e-9);
  EXPECT_DOUBLE_EQ(trace[2].option, 5.0);
  EXPECT_DOUBLE_EQ(trace[2].pnl(), pnl);
}

TEST(Hedging, CostsAreChargedOnEveryTrade) {
  const std::vector path{100.0, 110.0, 105.0};
  // Bought 0.63683 share at 100, then 0.18476 at 110, carried to maturity with interest.
  const double cost = 0.001 * (63.68306511756191 * std::exp(0.05) +
                               (0.8215875666655357 - 0.6368306511756191) * 110.0 * std::exp(0.025));
  EXPECT_NEAR(hedge_pnl(path, kCall, kMarket) - hedge_pnl(path, kCall, kMarket, 0.001), cost,
              1e-10);
}

TEST(Hedging, ErrorShrinksWithTheSquareRootOfTheFrequency) {
  const HedgingResult rare = simulate_hedging(kCall, kMarket, {.rebalances = 25, .paths = 20'000});
  const HedgingResult often =
      simulate_hedging(kCall, kMarket, {.rebalances = 100, .paths = 20'000});
  EXPECT_NEAR(rare.mean, 0.0, 4.0 * rare.std_error);
  EXPECT_NEAR(rare.std_dev / often.std_dev, 2.0, 0.15);
}

TEST(Hedging, MeanIsTheGapBetweenImpliedAndRealizedVol) {
  // With drift = rate the hedge gains nothing on average, for any frequency, so the mean P&L is the
  // premium received minus the fair premium, both carried to maturity.
  for (const OptionType type : {OptionType::Call, OptionType::Put})
    for (const double realized : {0.15, 0.25}) {
      const VanillaOption o{type, Exercise::European, 105.0, 0.5};
      const Market m{100.0, 0.04, 0.02, 0.20};
      Market fair = m;
      fair.vol = realized;
      const double expected =
          std::exp(0.02) * (black_scholes_price(o, m) - black_scholes_price(o, fair));
      const HedgingResult r = simulate_hedging(
          o, m, {.rebalances = 20, .realized_vol = realized, .drift = 0.04, .paths = 40'000});
      EXPECT_NEAR(r.mean, expected, 4.0 * r.std_error);
    }
}

TEST(Hedging, RejectsBadInput) {
  VanillaOption american = kCall;
  american.exercise = Exercise::American;
  EXPECT_THROW((void)hedge_pnl(std::vector{100.0}, kCall, kMarket), std::invalid_argument);
  EXPECT_THROW((void)hedge_pnl(std::vector{100.0, 101.0}, american, kMarket),
               std::invalid_argument);
}

}  // namespace
