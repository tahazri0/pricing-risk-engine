#include <gtest/gtest.h>

#include <cmath>
#include <functional>

#include "pre/aad/greeks.hpp"
#include "pre/aad/number.hpp"
#include "pre/engines/black_scholes.hpp"

namespace {

using namespace pre;
using aad::Number;
using aad::Tape;

TEST(Aad, HandCalculationFromTheManual) {
  // f(x, y) = x y + exp(x) at (1, 2): df/dx = y + e^x, df/dy = x.
  Tape::active().clear();
  const Number x(1.0), y(2.0);
  const Number f = x * y + exp(x);
  Tape::active().propagate(f.index(), 1.0);
  EXPECT_DOUBLE_EQ(f.value(), 2.0 + std::exp(1.0));
  EXPECT_DOUBLE_EQ(x.adjoint(), 2.0 + std::exp(1.0));
  EXPECT_DOUBLE_EQ(y.adjoint(), 1.0);
}

TEST(Aad, EveryOperatorMatchesFiniteDifferences) {
  const auto f = [](const auto& a, const auto& b) {
    using math::norm_cdf;
    using std::exp;
    using std::log;
    using std::sqrt;
    auto t = (a + b) * (a - b) / (a * b) + 2.0 * a - b / 3.0 + (1.0 - a) - (b - 0.5);
    t += exp(-a) + log(b) * sqrt(a) + norm_cdf(a - b) + 1.0 / b + (3.0 + a) + (b + 4.0);
    t += 0.25;
    return t;
  };
  const double a = 1.3, b = 0.7, h = 1e-6;
  Tape::active().clear();
  const Number x(a), y(b);
  const Number r = f(x, y);
  Tape::active().propagate(r.index(), 1.0);
  EXPECT_NEAR(r.value(), f(a, b), 1e-15);
  EXPECT_NEAR(x.adjoint(), (f(a + h, b) - f(a - h, b)) / (2.0 * h), 1e-8);
  EXPECT_NEAR(y.adjoint(), (f(a, b + h) - f(a, b - h)) / (2.0 * h), 1e-8);
}

TEST(Aad, BlackScholesMatchesClosedForms) {
  const Market m{100.0, 0.04, 0.02, 0.25};
  for (const OptionType type : {OptionType::Call, OptionType::Put}) {
    const VanillaOption o{type, Exercise::European, 110.0, 0.75};
    const Greeks exact = black_scholes_greeks(o, m);
    const auto g = aad::black_scholes(o, m);
    EXPECT_NEAR(g.price, exact.price, 1e-12);
    EXPECT_NEAR(g.delta, exact.delta, 1e-13);
    EXPECT_NEAR(g.vega, exact.vega, 1e-11);
    EXPECT_NEAR(g.rho, exact.rho, 1e-11);
    EXPECT_NEAR(g.theta, exact.theta, 1e-11);
    EXPECT_NEAR(g.dividend_rho, -exact.delta * 100.0 * 0.75, 1e-11);
  }
}

TEST(Aad, MonteCarloMatchesBumping) {
  const aad::TermStructureModel m{100.0, 0.01, {0.03, 0.035, 0.04, 0.04}, {0.18, 0.20, 0.22, 0.25}};
  const aad::AsianMcConfig c{.paths = 20'000};
  for (const OptionType type : {OptionType::Call, OptionType::Put}) {
    const VanillaOption o{type, Exercise::European, 100.0, 1.0};
    const auto a = aad::asian_aad(o, m, c);
    const auto b = aad::asian_bump(o, m, c);
    EXPECT_NEAR(a.price, b.price, 1e-10);
    EXPECT_NEAR(a.d_spot, b.d_spot, 1e-3);
    EXPECT_NEAR(a.d_dividend, b.d_dividend, 0.05);
    for (std::size_t i = 0; i < 4; ++i) {
      EXPECT_NEAR(a.d_rates[i], b.d_rates[i], 0.03);
      EXPECT_NEAR(a.d_vols[i], b.d_vols[i], 0.03);
    }
  }
}

TEST(Aad, OnePeriodAsianHasBlackScholesGreeks) {
  const VanillaOption o{OptionType::Call, Exercise::European, 100.0, 1.0};
  const auto a = aad::asian_aad(o, {100.0, 0.0, {0.05}, {0.2}}, {.paths = 400'000});
  const Greeks exact = black_scholes_greeks(o, {100.0, 0.05, 0.0, 0.2});
  EXPECT_NEAR(a.price, exact.price, 4.0 * a.std_error);
  EXPECT_NEAR(a.d_spot, exact.delta, 0.005);
  EXPECT_NEAR(a.d_vols[0], exact.vega, 0.5);
}

TEST(Aad, TapeMemoryDoesNotGrowWithPaths) {
  const VanillaOption o{OptionType::Call, Exercise::European, 100.0, 1.0};
  const aad::TermStructureModel m{100.0, 0.0, {0.05, 0.05}, {0.2, 0.2}};
  (void)aad::asian_aad(o, m, {.paths = 10});
  const std::size_t small = Tape::active().size();
  (void)aad::asian_aad(o, m, {.paths = 10'000});
  EXPECT_EQ(Tape::active().size(), small);
}

TEST(Aad, DigitalPayoffNeedsSmoothing) {
  // The derivative of a hard step is zero on every path; a narrow call spread restores it.
  const double exact = std::exp(-0.05) * math::norm_pdf(0.15) / (100.0 * 0.2);
  const double drift = 0.03, sd = 0.2, width = 2.0;
  Tape& tape = Tape::active();
  tape.clear();
  const Number spot(100.0);
  const std::size_t mark = tape.size();
  constexpr int n = 200'000;
  for (int i = 0; i < n; ++i) {
    const Number s = spot * std::exp(drift + sd * math::norm_inv((i + 0.5) / n));
    const Number digital =
        (positive_part(s - (100.0 - width)) - positive_part(s - (100.0 + width))) / (2.0 * width);
    tape.propagate(digital.index(), std::exp(-0.05) / n, mark);
    tape.rewind(mark);
  }
  EXPECT_NEAR(spot.adjoint(), exact, 1e-4);
}

}  // namespace
