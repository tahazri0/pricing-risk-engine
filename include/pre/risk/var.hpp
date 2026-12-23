#pragma once

#include <vector>

namespace pre::risk {

/// Historical value at risk: the k-th worst loss of n, with k = ceil((1 - level) n).
/// Losses are returned as positive numbers.
[[nodiscard]] double value_at_risk(std::vector<double> pnl, double level);

/// Expected shortfall: mean of the worst (1 - level) fraction of outcomes, the last one being
/// counted for the fraction of it that is needed.
[[nodiscard]] double expected_shortfall(std::vector<double> pnl, double level);

}  // namespace pre::risk
