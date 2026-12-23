#include "pre/math/root_finding.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace pre::math {
namespace {

void require_bracket(double flo, double fhi) {
  if (!(flo * fhi <= 0.0)) throw std::invalid_argument("root finding: root is not bracketed");
}

}  // namespace

RootResult bisection(const Function& f, double lo, double hi, double tol, int max_iter) {
  double flo = f(lo);
  require_bracket(flo, f(hi));
  if (flo == 0.0) return {lo, 0, true};
  for (int i = 1; i <= max_iter; ++i) {
    const double mid = 0.5 * (lo + hi);
    const double fmid = f(mid);
    if (fmid == 0.0 || 0.5 * (hi - lo) < tol) return {mid, i, true};
    if ((fmid < 0.0) == (flo < 0.0)) {
      lo = mid;
      flo = fmid;
    } else {
      hi = mid;
    }
  }
  return {0.5 * (lo + hi), max_iter, false};
}

RootResult newton_safe(const Function& f, const Function& df, double lo, double hi, double tol,
                       int max_iter) {
  const double flo = f(lo);
  const double fhi = f(hi);
  require_bracket(flo, fhi);
  if (flo == 0.0) return {lo, 0, true};
  if (fhi == 0.0) return {hi, 0, true};
  double x = 0.5 * (lo + hi);
  for (int i = 1; i <= max_iter; ++i) {
    const double fx = f(x);
    if (fx == 0.0) return {x, i, true};
    if ((fx < 0.0) == (flo < 0.0)) {
      lo = x;
    } else {
      hi = x;
    }
    const double slope = df(x);
    double next = x - fx / slope;
    if (!(next > lo && next < hi)) next = 0.5 * (lo + hi);  // also catches NaN and zero slope
    if (std::abs(next - x) < tol) return {next, i, true};
    x = next;
  }
  return {x, max_iter, false};
}

RootResult brent(const Function& f, double lo, double hi, double tol, int max_iter) {
  double a = lo, b = hi;
  double fa = f(a), fb = f(b);
  require_bracket(fa, fb);
  double c = a, fc = fa;
  double d = b - a, e = d;
  for (int i = 1; i <= max_iter; ++i) {
    if ((fb > 0.0) == (fc > 0.0)) {
      c = a;
      fc = fa;
      d = e = b - a;
    }
    if (std::abs(fc) < std::abs(fb)) {
      a = b;
      b = c;
      c = a;
      fa = fb;
      fb = fc;
      fc = fa;
    }
    const double eps = 2.0 * std::numeric_limits<double>::epsilon() * std::abs(b) + 0.5 * tol;
    const double half = 0.5 * (c - b);
    if (std::abs(half) <= eps || fb == 0.0) return {b, i, true};
    if (std::abs(e) >= eps && std::abs(fa) > std::abs(fb)) {
      const double s = fb / fa;
      double p = 0.0, q = 0.0;
      if (a == c) {  // secant
        p = 2.0 * half * s;
        q = 1.0 - s;
      } else {  // inverse quadratic interpolation
        const double u = fa / fc;
        const double r = fb / fc;
        p = s * (2.0 * half * u * (u - r) - (b - a) * (r - 1.0));
        q = (u - 1.0) * (r - 1.0) * (s - 1.0);
      }
      if (p > 0.0) q = -q;
      p = std::abs(p);
      if (2.0 * p < std::min(3.0 * half * q - std::abs(eps * q), std::abs(e * q))) {
        e = d;
        d = p / q;
      } else {
        d = e = half;
      }
    } else {
      d = e = half;
    }
    a = b;
    fa = fb;
    b += std::abs(d) > eps ? d : std::copysign(eps, half);
    fb = f(b);
  }
  return {b, max_iter, false};
}

}  // namespace pre::math
