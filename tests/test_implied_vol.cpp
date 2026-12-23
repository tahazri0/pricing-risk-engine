#include <gtest/gtest.h>

#include <cmath>

#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"
#include "pre/vol/implied_vol.hpp"

namespace {

using namespace pre;

TEST(ImpliedVol, EuropeanRoundTrip) {
  for (const OptionType type : {OptionType::Call, OptionType::Put})
    for (const double k : {70.0, 100.0, 140.0})
      for (const double t : {0.1, 1.0, 3.0})
        for (const double vol : {0.15, 0.4, 1.2}) {
          const VanillaOption o{type, Exercise::European, k, t};
          const Market m{100.0, 0.03, 0.01, vol};
          const double price = black_scholes_price(o, m);
          const double vega = black_scholes_greeks(o, m).vega;
          if (vega < 1e-4) continue;  // the price no longer carries the information
          const auto iv = implied_vol(price, o, m);
          ASSERT_TRUE(iv.has_value());
          EXPECT_NEAR(*iv, vol, 1e-8) << k << ' ' << t << ' ' << vol;
        }
}

TEST(ImpliedVol, AmericanRoundTrip) {
  const VanillaOption o{OptionType::Put, Exercise::American, 105.0, 0.5};
  const Market m{100.0, 0.04, 0.01, 0.22};
  const auto iv = implied_vol(binomial_price(o, m, 201), o, m, 201);
  ASSERT_TRUE(iv.has_value());
  EXPECT_NEAR(*iv, 0.22, 1e-7);
}

TEST(ImpliedVol, RejectsImpossiblePrices) {
  const VanillaOption o{OptionType::Call, Exercise::European, 80.0, 1.0};
  const Market m{100.0, 0.0, 0.0, 0.0};
  EXPECT_FALSE(implied_vol(19.0, o, m).has_value());   // below intrinsic value
  EXPECT_FALSE(implied_vol(100.5, o, m).has_value());  // above the spot
  EXPECT_FALSE(implied_vol(std::nan(""), o, m).has_value());
}

}  // namespace
