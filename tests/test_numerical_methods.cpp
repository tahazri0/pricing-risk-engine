#include <gtest/gtest.h>

#include <cmath>

#include "pre/engines/binomial.hpp"
#include "pre/engines/black_scholes.hpp"
#include "pre/engines/monte_carlo.hpp"
#include "pre/engines/pde.hpp"

namespace {

using namespace pre;

constexpr Market kMarket{100.0, 0.05, 0.0, 0.20};
constexpr VanillaOption kCall{OptionType::Call, Exercise::European, 100.0, 1.0};

TEST(MonteCarlo, ConfidenceIntervalsCoverTheExactPrice) {
  const double exact = black_scholes_price(kCall, kMarket);
  int inside = 0;
  for (std::uint64_t seed = 1; seed <= 200; ++seed) {
    const McResult r = mc_european(kCall, kMarket, {.samples = 5'000, .seed = seed});
    inside += r.lower95() <= exact && exact <= r.upper95() ? 1 : 0;
  }
  EXPECT_GE(inside, 180);  // 190 expected, standard deviation 3
  EXPECT_LE(inside, 199);
}

TEST(MonteCarlo, VarianceReductionWorksAndStaysUnbiased) {
  const double exact = black_scholes_price(kCall, kMarket);
  const McResult plain = mc_european(kCall, kMarket, {.samples = 100'000});
  const McResult anti = mc_european(kCall, kMarket, {.samples = 50'000, .antithetic = true});
  const McResult control =
      mc_european(kCall, kMarket, {.samples = 100'000, .control_variate = true});
  for (const McResult& r : {plain, anti, control}) EXPECT_NEAR(r.price, exact, 4.0 * r.std_error);
  EXPECT_LT(anti.std_error, plain.std_error);  // same number of payoffs evaluated
  EXPECT_LT(control.std_error, 0.5 * plain.std_error);
}

TEST(MonteCarlo, ResultDoesNotDependOnTheNumberOfThreads) {
  for (const std::size_t samples : {5'000U, 100'000U}) {
    const McConfig one{.samples = samples, .antithetic = true, .control_variate = true};
    for (const unsigned threads : {2U, 3U, 8U}) {
      McConfig many = one;
      many.threads = threads;
      EXPECT_EQ(mc_european(kCall, kMarket, one).price, mc_european(kCall, kMarket, many).price);
      EXPECT_EQ(mc_asian(kCall, kMarket, 5, one).std_error,
                mc_asian(kCall, kMarket, 5, many).std_error);
    }
  }
  EXPECT_THROW((void)mc_european(kCall, kMarket, {.threads = 0}), std::invalid_argument);
}

TEST(MonteCarlo, AsianOption) {
  // One fixing: the average is the final spot, so both Asian options are European options.
  const double exact = black_scholes_price(kCall, kMarket);
  EXPECT_NEAR(geometric_asian_price(kCall, kMarket, 1), exact, 1e-12);

  const McResult plain = mc_asian(kCall, kMarket, 12, {.samples = 100'000});
  const McResult control =
      mc_asian(kCall, kMarket, 12, {.samples = 100'000, .seed = 1, .control_variate = true});
  EXPECT_NEAR(plain.price, control.price, 4.0 * plain.std_error);
  EXPECT_LT(control.std_error, 0.1 * plain.std_error);
  EXPECT_GT(control.price, geometric_asian_price(kCall, kMarket, 12));  // arithmetic >= geometric
}

TEST(Pde, MatchesBlackScholes) {
  for (const OptionType type : {OptionType::Call, OptionType::Put})
    for (const double k : {80.0, 100.0, 123.0}) {
      const Market m{100.0, 0.05, 0.02, 0.25};
      const VanillaOption o{type, Exercise::European, k, 0.8};
      const PdeResult r = pde_price(o, m);
      const Greeks g = black_scholes_greeks(o, m);
      EXPECT_NEAR(r.price, g.price, 2e-3) << k;
      EXPECT_NEAR(r.delta, g.delta, 1e-4) << k;
      EXPECT_NEAR(r.gamma, g.gamma, 1e-5) << k;
    }
}

TEST(Pde, SecondOrderConvergence) {
  const double exact = black_scholes_price(kCall, kMarket);
  const double coarse = std::abs(pde_price(kCall, kMarket, {100, 100}).price - exact);
  const double fine = std::abs(pde_price(kCall, kMarket, {200, 200}).price - exact);
  EXPECT_NEAR(coarse / fine, 4.0, 1.0);
}

TEST(Pde, AmericanMatchesTheTree) {
  const Market m{100.0, 0.05, 0.03, 0.25};
  for (const double k : {90.0, 100.0, 115.0}) {
    const VanillaOption put{OptionType::Put, Exercise::American, k, 1.0};
    const VanillaOption call{OptionType::Call, Exercise::American, k, 1.0};
    EXPECT_NEAR(pde_price(put, m, {800, 800}).price, binomial_price(put, m, 3000), 4e-3) << k;
    EXPECT_NEAR(pde_price(call, m, {800, 800}).price, binomial_price(call, m, 3000), 4e-3) << k;
  }
}

}  // namespace
