#pragma once

#include <algorithm>
#include <stdexcept>

namespace pre {

enum class OptionType { Call, Put };
enum class Exercise { European, American };

/// The contract only: no market data and no pricing method.
struct VanillaOption {
  OptionType type = OptionType::Call;
  Exercise exercise = Exercise::European;
  double strike = 0.0;
  double maturity = 0.0;  ///< in years
};

[[nodiscard]] inline double payoff(OptionType type, double spot, double strike) noexcept {
  return std::max(type == OptionType::Call ? spot - strike : strike - spot, 0.0);
}

/// Flat Black-Scholes market: continuously compounded rate and dividend yield.
struct Market {
  double spot = 0.0;
  double rate = 0.0;
  double dividend = 0.0;
  double vol = 0.0;
};

inline void validate(const VanillaOption& o, const Market& m) {
  if (!(o.strike > 0.0)) throw std::invalid_argument("strike must be positive");
  if (!(o.maturity >= 0.0)) throw std::invalid_argument("maturity must be non-negative");
  if (!(m.spot > 0.0)) throw std::invalid_argument("spot must be positive");
  if (!(m.vol >= 0.0)) throw std::invalid_argument("volatility must be non-negative");
}

}  // namespace pre
