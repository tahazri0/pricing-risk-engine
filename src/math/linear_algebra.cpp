#include "pre/math/linear_algebra.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <utility>

namespace pre::math {

std::vector<double> solve_tridiagonal(std::span<const double> lower, std::span<const double> diag,
                                      std::span<const double> upper, std::span<const double> rhs) {
  const std::size_t n = diag.size();
  if (n == 0 || lower.size() != n || upper.size() != n || rhs.size() != n)
    throw std::invalid_argument("solve_tridiagonal: size mismatch");
  std::vector<double> c(n), x(n);
  double pivot = diag[0];
  c[0] = upper[0] / pivot;
  x[0] = rhs[0] / pivot;
  for (std::size_t i = 1; i < n; ++i) {
    pivot = diag[i] - lower[i] * c[i - 1];
    c[i] = upper[i] / pivot;
    x[i] = (rhs[i] - lower[i] * x[i - 1]) / pivot;
  }
  for (std::size_t i = n - 1; i-- > 0;) x[i] -= c[i] * x[i + 1];
  return x;
}

std::vector<double> solve_dense(std::vector<double> a, std::vector<double> b) {
  const std::size_t n = b.size();
  if (a.size() != n * n) throw std::invalid_argument("solve_dense: size mismatch");
  for (std::size_t k = 0; k < n; ++k) {
    std::size_t pivot = k;
    for (std::size_t i = k + 1; i < n; ++i)
      if (std::abs(a[i * n + k]) > std::abs(a[pivot * n + k])) pivot = i;
    if (a[pivot * n + k] == 0.0) throw std::runtime_error("solve_dense: singular matrix");
    if (pivot != k) {
      for (std::size_t j = 0; j < n; ++j) std::swap(a[k * n + j], a[pivot * n + j]);
      std::swap(b[k], b[pivot]);
    }
    for (std::size_t i = k + 1; i < n; ++i) {
      const double m = a[i * n + k] / a[k * n + k];
      for (std::size_t j = k; j < n; ++j) a[i * n + j] -= m * a[k * n + j];
      b[i] -= m * b[k];
    }
  }
  for (std::size_t i = n; i-- > 0;) {
    for (std::size_t j = i + 1; j < n; ++j) b[i] -= a[i * n + j] * b[j];
    b[i] /= a[i * n + i];
  }
  return b;
}

LeastSquaresResult levenberg_marquardt(const ResidualFunction& residuals, std::vector<double> x0,
                                       int max_iter, double tol) {
  const auto half_norm = [](const std::vector<double>& r) {
    double s = 0.0;
    for (const double v : r) s += v * v;
    return 0.5 * s;
  };
  const std::size_t n = x0.size();
  LeastSquaresResult result{std::move(x0), 0.0, 0, false};
  std::vector<double> r = residuals(result.x);
  const std::size_t m = r.size();
  result.cost = half_norm(r);
  double lambda = 1e-3;

  for (int iter = 1; iter <= max_iter; ++iter) {
    result.iterations = iter;
    std::vector<double> jac(m * n);
    for (std::size_t j = 0; j < n; ++j) {
      const double h = 1e-6 * std::max(1.0, std::abs(result.x[j]));
      std::vector<double> xp = result.x, xm = result.x;
      xp[j] += h;
      xm[j] -= h;
      const std::vector<double> rp = residuals(xp), rm = residuals(xm);
      for (std::size_t i = 0; i < m; ++i) jac[i * n + j] = (rp[i] - rm[i]) / (2.0 * h);
    }
    std::vector<double> jtj(n * n, 0.0), gradient(n, 0.0);
    for (std::size_t i = 0; i < m; ++i)
      for (std::size_t j = 0; j < n; ++j) {
        gradient[j] += jac[i * n + j] * r[i];
        for (std::size_t k = 0; k < n; ++k) jtj[j * n + k] += jac[i * n + j] * jac[i * n + k];
      }

    bool improved = false;
    while (lambda < 1e12) {
      std::vector<double> a = jtj, b(n);
      for (std::size_t j = 0; j < n; ++j) {
        a[j * n + j] += lambda * std::max(jtj[j * n + j], 1e-12);
        b[j] = -gradient[j];
      }
      const std::vector<double> step = solve_dense(std::move(a), std::move(b));
      std::vector<double> x = result.x;
      for (std::size_t j = 0; j < n; ++j) x[j] += step[j];
      std::vector<double> trial = residuals(x);
      const double cost = half_norm(trial);
      if (cost < result.cost) {  // false when cost is NaN
        const double gain = result.cost - cost;
        const double previous = result.cost;
        result.x = std::move(x);
        result.cost = cost;
        r = std::move(trial);
        lambda = std::max(lambda * 0.2, 1e-12);
        improved = true;
        if (gain <= tol * previous) {
          result.converged = true;
          return result;
        }
        break;
      }
      lambda *= 5.0;
    }
    if (!improved) {  // no descent direction left: a minimum to working precision
      result.converged = true;
      return result;
    }
  }
  return result;
}

}  // namespace pre::math
