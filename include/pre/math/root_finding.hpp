#pragma once

#include <functional>

namespace pre::math {

struct RootResult {
  double root = 0.0;
  int iterations = 0;
  bool converged = false;
};

using Function = std::function<double(double)>;

/// Bisection: slow (one bit per step) but certain. f(lo) and f(hi) must have opposite signs.
[[nodiscard]] RootResult bisection(const Function& f, double lo, double hi, double tol = 1e-12,
                                   int max_iter = 200);

/// Newton's method kept inside a bracket: falls back to bisection when a step leaves it.
[[nodiscard]] RootResult newton_safe(const Function& f, const Function& df, double lo, double hi,
                                     double tol = 1e-12, int max_iter = 100);

/// Brent's method: bisection combined with secant and inverse quadratic interpolation.
[[nodiscard]] RootResult brent(const Function& f, double lo, double hi, double tol = 1e-12,
                               int max_iter = 100);

}  // namespace pre::math
