#pragma once

#include <functional>
#include <span>
#include <vector>

namespace pre::math {

/// Thomas algorithm for a tridiagonal system. lower[0] and upper[n-1] are ignored.
[[nodiscard]] std::vector<double> solve_tridiagonal(std::span<const double> lower,
                                                    std::span<const double> diag,
                                                    std::span<const double> upper,
                                                    std::span<const double> rhs);

/// Gaussian elimination with partial pivoting; `a` is row-major, n x n.
[[nodiscard]] std::vector<double> solve_dense(std::vector<double> a, std::vector<double> b);

struct LeastSquaresResult {
  std::vector<double> x;
  double cost = 0.0;  ///< half the sum of squared residuals
  int iterations = 0;
  bool converged = false;
};

using ResidualFunction = std::function<std::vector<double>(const std::vector<double>&)>;

/// Levenberg-Marquardt with a central finite-difference Jacobian.
[[nodiscard]] LeastSquaresResult levenberg_marquardt(const ResidualFunction& residuals,
                                                     std::vector<double> x0, int max_iter = 200,
                                                     double tol = 1e-14);

}  // namespace pre::math
