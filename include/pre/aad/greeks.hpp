#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "pre/instruments/option.hpp"

namespace pre::aad {

/// First-order Black-Scholes sensitivities in raw units, all from one backward pass.
struct BsSensitivities {
  double price = 0.0;
  double delta = 0.0;
  double vega = 0.0;
  double rho = 0.0;
  double dividend_rho = 0.0;
  double theta = 0.0;  ///< minus the derivative with respect to maturity
};
[[nodiscard]] BsSensitivities black_scholes(const VanillaOption& option, const Market& market);

/// Arithmetic Asian option under Black-Scholes with piecewise-constant rate and volatility:
/// one fixing at the end of each of N equal periods, hence 2N + 2 market inputs.
struct TermStructureModel {
  double spot = 0.0;
  double dividend = 0.0;
  std::vector<double> rates;
  std::vector<double> vols;
};

struct AsianSensitivities {
  double price = 0.0;
  double std_error = 0.0;
  double d_spot = 0.0;
  double d_dividend = 0.0;
  std::vector<double> d_rates;
  std::vector<double> d_vols;
};

struct AsianMcConfig {
  std::size_t paths = 20'000;
  std::uint64_t seed = 42;
};

[[nodiscard]] double asian_price(const VanillaOption& option, const TermStructureModel& model,
                                 const AsianMcConfig& config);

/// Every sensitivity from one simulation. The tape is rewound after each path, so memory does
/// not grow with the number of paths.
[[nodiscard]] AsianSensitivities asian_aad(const VanillaOption& option,
                                           const TermStructureModel& model,
                                           const AsianMcConfig& config);

/// The same sensitivities by central differences: 2 (2N + 2) valuations. The random
/// draws are generated once and reused, which is the fair way to time this method.
[[nodiscard]] AsianSensitivities asian_bump(const VanillaOption& option,
                                            const TermStructureModel& model,
                                            const AsianMcConfig& config, double bump = 1e-4);

}  // namespace pre::aad
