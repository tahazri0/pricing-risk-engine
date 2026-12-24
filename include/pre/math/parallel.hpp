#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <future>
#include <stdexcept>
#include <utility>
#include <vector>

#include "pre/math/random.hpp"

namespace pre::math {

/// Runs a simulation of `samples` draws cut into fixed blocks, each with its own random stream.
/// `simulate(generator, n)` returns the statistics of n samples, which must have `merge`.
/// The cut does not depend on `threads` and blocks are merged in order, so the result is the same
/// to the last bit for any number of threads.
template <class Simulate>
[[nodiscard]] auto simulate_blocks(std::size_t samples, std::uint64_t seed, unsigned threads,
                                   const Simulate& simulate) {
  constexpr std::size_t block_size = 8192;
  if (samples == 0 || threads == 0)
    throw std::invalid_argument("simulation: samples and threads must be positive");
  using Statistics = decltype(simulate(std::declval<NormalGenerator&>(), samples));
  const std::size_t blocks = (samples + block_size - 1) / block_size;
  std::vector<Statistics> results(blocks);
  std::atomic<std::size_t> next{0};
  const auto work = [&] {
    for (std::size_t b = next++; b < blocks; b = next++) {
      NormalGenerator normal(seed, b);
      results[b] = simulate(normal, std::min(block_size, samples - b * block_size));
    }
  };
  {
    std::vector<std::future<void>> helpers;
    const std::size_t workers = std::min<std::size_t>(threads, blocks);
    for (std::size_t i = 1; i < workers; ++i)
      helpers.push_back(std::async(std::launch::async, work));
    work();
    for (auto& h : helpers) h.get();  // waits, and rethrows an exception raised in a thread
  }
  Statistics total = results.front();
  for (std::size_t b = 1; b < blocks; ++b) total.merge(results[b]);
  return total;
}

}  // namespace pre::math
