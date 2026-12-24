#pragma once

#include <cstddef>
#include <cstdint>

#include "pre/instruments/option.hpp"

namespace pre {

struct McConfig {
  std::size_t samples = 100'000;  ///< independent samples; an antithetic sample uses two paths
  std::uint64_t seed = 42;
  bool antithetic = false;
  bool control_variate = false;
  unsigned threads = 1;  ///< changes the speed, never the result
};

struct McResult {
  double price = 0.0;
  double std_error = 0.0;
  [[nodiscard]] double lower95() const noexcept { return price - 1.959963984540054 * std_error; }
  [[nodiscard]] double upper95() const noexcept { return price + 1.959963984540054 * std_error; }
};

/// European option, simulated in one exact step. The control variate is the discounted spot.
[[nodiscard]] McResult mc_european(const VanillaOption& option, const Market& market,
                                   const McConfig& config);

/// Arithmetic-average Asian option observed at `fixings` equally spaced dates.
/// The control variate is the geometric-average Asian option, which has a closed form.
[[nodiscard]] McResult mc_asian(const VanillaOption& option, const Market& market, int fixings,
                                const McConfig& config);

/// Closed form of the discretely monitored geometric-average Asian option.
[[nodiscard]] double geometric_asian_price(const VanillaOption& option, const Market& market,
                                           int fixings);

}  // namespace pre
