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

  /// Generator number `stream` of a family sharing one seed. Stream 0 is NormalGenerator(seed);
  /// the state of the others is filled by std::seed_seq from the pair (seed, stream).
  NormalGenerator(std::uint64_t seed, std::uint64_t stream) : engine_(seed) {
    if (stream == 0) return;
    std::seed_seq sequence{low(seed), high(seed), low(stream), high(stream)};
    engine_.seed(sequence);
  }

  [[nodiscard]] double uniform() {
    // 53 random bits, centred in their cell: never exactly 0 or 1.
    return (static_cast<double>(engine_() >> 11U) + 0.5) * 0x1.0p-53;
  }

  [[nodiscard]] double operator()() { return norm_inv(uniform()); }

 private:
  static std::uint32_t low(std::uint64_t x) { return static_cast<std::uint32_t>(x); }
  static std::uint32_t high(std::uint64_t x) { return static_cast<std::uint32_t>(x >> 32U); }

  std::mt19937_64 engine_;
};

}  // namespace pre::math
