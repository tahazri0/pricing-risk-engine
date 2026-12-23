#pragma once

/// Standard normal distribution N(0, 1).
namespace pre::math {

/// Density exp(-x^2 / 2) / sqrt(2 pi).
[[nodiscard]] double norm_pdf(double x) noexcept;

/// P(Z <= x), computed with erfc so that the left tail keeps its relative accuracy.
[[nodiscard]] double norm_cdf(double x) noexcept;

/// Inverse of norm_cdf on (0, 1). Throws std::domain_error outside.
[[nodiscard]] double norm_inv(double p);

}  // namespace pre::math
