#pragma once

#include <cstdint>
#include <random>

#include "pre/math/normal.hpp"

namespace pre::math {

/// Standard normal draws. std::normal_distribution differs between standard libraries, so the
/// inverse CDF is applied to mt19937_64, whose output is fixed by the C++ standard.
class NormalGenerator {
 public:
  explicit NormalGenerator(std::uint64_t seed) : engine_(seed) {}

  [[nodiscard]] double uniform() {
    // 53 random bits, centred in their cell: never exactly 0 or 1.
    return (static_cast<double>(engine_() >> 11U) + 0.5) * 0x1.0p-53;
  }

  [[nodiscard]] double operator()() { return norm_inv(uniform()); }

 private:
  std::mt19937_64 engine_;
};

}  // namespace pre::math
