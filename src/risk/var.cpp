#include "pre/risk/var.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace pre::risk {
namespace {

double tail_count(std::vector<double>& pnl, double level) {
  if (pnl.empty()) throw std::invalid_argument("risk measure: empty P&L sample");
  if (!(level > 0.0 && level < 1.0))
    throw std::invalid_argument("risk measure: level must lie in (0, 1)");
  std::sort(pnl.begin(), pnl.end());
  return (1.0 - level) * static_cast<double>(pnl.size());
}

}  // namespace

double value_at_risk(std::vector<double> pnl, double level) {
  const double tail = tail_count(pnl, level);
  // The tolerance absorbs rounding: 0.01 * 500 must count as 5, not 5.000000000000004.
  const auto k = static_cast<std::size_t>(std::max(std::ceil(tail - 1e-9), 1.0));
  return -pnl[k - 1];
}

double expected_shortfall(std::vector<double> pnl, double level) {
  const double tail = tail_count(pnl, level);
  double sum = 0.0, remaining = tail;
  for (const double x : pnl) {
    if (remaining <= 0.0) break;
    sum += std::min(remaining, 1.0) * x;
    remaining -= 1.0;
  }
  return -sum / tail;
}

}  // namespace pre::risk
