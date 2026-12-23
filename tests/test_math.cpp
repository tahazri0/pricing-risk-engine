#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>

#include "pre/math/normal.hpp"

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

}  // namespace
