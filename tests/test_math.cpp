#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "pre/market/yield_curve.hpp"
#include "pre/math/linear_algebra.hpp"
#include "pre/math/normal.hpp"
#include "pre/math/random.hpp"
#include "pre/math/root_finding.hpp"

namespace {

using namespace pre::math;

TEST(Normal, ReferenceValues) {  // mpmath, 30 digits
  EXPECT_DOUBLE_EQ(norm_pdf(0.0), 0.39894228040143267794);
  EXPECT_NEAR(norm_cdf(1.0), 0.84134474606854294859, 1e-15);
  EXPECT_NEAR(norm_cdf(-10.0) / 7.619853024160526066e-24, 1.0, 1e-13);
}

TEST(Normal, CdfMatchesSimpsonIntegralOfPdf) {
  for (const double x : {-3.0, -0.3, 0.5, 1.7, 4.0}) {
    constexpr int n = 2000;
    const double h = x / n;
    double sum = norm_pdf(0.0) + norm_pdf(x);
    for (int i = 1; i < n; ++i) sum += (i % 2 == 1 ? 4.0 : 2.0) * norm_pdf(i * h);
    EXPECT_NEAR(norm_cdf(x), 0.5 + sum * h / 3.0, 1e-12) << "x = " << x;
  }
}

TEST(Normal, InverseRoundTrip) {
  for (const double p : {1e-300, 1e-20, 1e-6, 0.02, 0.3, 0.5})
    EXPECT_NEAR(norm_cdf(norm_inv(p)) / p, 1.0, 1e-12) << "p = " << p;
  EXPECT_NEAR(norm_inv(0.975), 1.959963984540054, 1e-14);
  EXPECT_THROW((void)norm_inv(0.0), std::domain_error);
  EXPECT_THROW((void)norm_inv(1.0), std::domain_error);
}

TEST(RootFinding, AllMethodsAgree) {
  const auto f = [](double x) { return std::exp(x) - 5.0; };
  const auto df = [](double x) { return std::exp(x); };
  const double exact = std::log(5.0);
  const RootResult slow = bisection(f, 0.0, 10.0);
  const RootResult newton = newton_safe(f, df, 0.0, 10.0);
  const RootResult fast = brent(f, 0.0, 10.0);
  for (const RootResult& r : {slow, newton, fast}) {
    EXPECT_TRUE(r.converged);
    EXPECT_NEAR(r.root, exact, 1e-11);
  }
  EXPECT_LT(newton.iterations, slow.iterations);
  EXPECT_LT(fast.iterations, slow.iterations);
}

TEST(RootFinding, NewtonSurvivesAFlatStart) {
  // Plain Newton diverges on atan from x = 3; the bracket keeps this version safe.
  const auto r = newton_safe([](double x) { return std::atan(x); },
                             [](double x) { return 1.0 / (1.0 + x * x); }, -1.0, 7.0);
  EXPECT_TRUE(r.converged);
  EXPECT_NEAR(r.root, 0.0, 1e-12);
}

TEST(RootFinding, RejectsMissingBracket) {
  const auto f = [](double x) { return x * x + 1.0; };
  EXPECT_THROW((void)brent(f, -1.0, 1.0), std::invalid_argument);
  EXPECT_THROW((void)bisection(f, -1.0, 1.0), std::invalid_argument);
}

TEST(LinearAlgebra, TridiagonalMatchesDense) {
  const std::vector<double> lo{0, -1, -0.5, -1.2}, di{3, 4, 3.5, 5}, up{-1, -0.7, -1, 0};
  const std::vector<double> rhs{1, 2, 3, 4};
  const std::vector<double> dense{3, -1, 0, 0, -1, 4, -0.7, 0, 0, -0.5, 3.5, -1, 0, 0, -1.2, 5};
  const auto x = solve_tridiagonal(lo, di, up, rhs);
  const auto y = solve_dense(dense, rhs);
  for (std::size_t i = 0; i < 4; ++i) EXPECT_NEAR(x[i], y[i], 1e-14);
}

TEST(LinearAlgebra, LevenbergMarquardtSolvesRosenbrock) {
  const auto r = levenberg_marquardt(
      [](const std::vector<double>& x) {
        return std::vector<double>{10.0 * (x[1] - x[0] * x[0]), 1.0 - x[0]};
      },
      {-1.2, 1.0});
  EXPECT_TRUE(r.converged);
  EXPECT_NEAR(r.x[0], 1.0, 1e-6);
  EXPECT_NEAR(r.x[1], 1.0, 1e-6);
}

TEST(Random, ReproducibleWithTheRightMoments) {
  NormalGenerator a(7), b(7);
  for (int i = 0; i < 100; ++i) EXPECT_EQ(a(), b());
  double m1 = 0.0, m2 = 0.0, m4 = 0.0;
  constexpr int n = 200'000;
  for (int i = 0; i < n; ++i) {
    const double z = a();
    m1 += z / n;
    m2 += z * z / n;
    m4 += z * z * z * z / n;
  }
  EXPECT_NEAR(m1, 0.0, 0.01);
  EXPECT_NEAR(m2, 1.0, 0.015);
  EXPECT_NEAR(m4, 3.0, 0.12);
}

TEST(YieldCurve, InterpolatesAndDiscounts) {
  const pre::YieldCurve c({0.5, 1.0, 2.0}, {0.03, 0.04, 0.05});
  EXPECT_DOUBLE_EQ(c.zero_rate(1.0), 0.04);
  EXPECT_DOUBLE_EQ(c.zero_rate(0.1), 0.03);
  EXPECT_DOUBLE_EQ(c.zero_rate(9.0), 0.05);
  EXPECT_NEAR(c.discount(2.0), std::exp(-0.10), 1e-15);
  // Discounting to 2 years equals discounting to 1.3 years then along the forward.
  EXPECT_NEAR(c.discount(2.0), c.discount(1.3) * std::exp(-0.7 * c.forward_rate(1.3, 2.0)), 1e-15);
  EXPECT_THROW(pre::YieldCurve({1.0, 1.0}, {0.0, 0.0}), std::invalid_argument);
}

}  // namespace
